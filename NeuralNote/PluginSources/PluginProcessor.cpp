#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "ComputeDevices.h"

NeuralNoteAudioProcessor::NeuralNoteAudioProcessor()
    : mAPVTS(*this, nullptr, NnId::ParametersId, ParameterHelpers::createParameterLayout())
{
    for (size_t i = 0; i < mParams.size(); i++) {
        auto pid = static_cast<ParameterHelpers::ParamIdEnum>(i);
        mParams[i] = mAPVTS.getParameter(ParameterHelpers::getIdStr(pid));
    }

    mSourceAudioManager = std::make_unique<SourceAudioManager>(this);
    mPlayer = std::make_unique<Player>(this);
    mTranscriptionManager = std::make_unique<TranscriptionManager>(this);

    // After mPlayer: it pushes every fader it holds into that player's synth.
    mInstrumentMixer = std::make_unique<InstrumentMixer>(this);

    NnLogger::write(NnLogger::Level::Info, "NeuralNoteAudioProcessor: instance created");
}

NeuralNoteAudioProcessor::~NeuralNoteAudioProcessor()
{
    cancelPendingUpdate();

    // A host deletes every instance before it unloads the binary.
    ComputeDevices::waitForBackgroundWork();

    NnLogger::write(NnLogger::Level::Info, "NeuralNoteAudioProcessor: instance destroyed");
}

void NeuralNoteAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    NnLogger::write(NnLogger::Level::Debug,
                    "NeuralNoteAudioProcessor: prepareToPlay: " + String(sampleRate) + " Hz, block size "
                        + String(samplesPerBlock));

    mSourceAudioManager->prepareToPlay(sampleRate, samplesPerBlock);
    mPlayer->prepareToPlay(sampleRate, samplesPerBlock);
}

void NeuralNoteAudioProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    mSourceAudioManager->processBlock(buffer);

    auto is_mute = mParams[ParameterHelpers::MuteId]->getValue() > 0.5f;

    if (is_mute) {
        buffer.clear();
    }

    mPlayer->processBlock(buffer, midiMessages);
}

AudioProcessorEditor* NeuralNoteAudioProcessor::createEditor()
{
    return new NeuralNoteEditor(*this);
}

void NeuralNoteAudioProcessor::getStateInformation(MemoryBlock& destData)
{
    auto full_state_tree = ValueTree(NnId::FullStateId);

    full_state_tree.setProperty(NnId::NeuralNoteVersionId, ProjectInfo::versionString, nullptr);

    // PARAMETERS
    auto apvts = mAPVTS.copyState();
    jassert(apvts.getType() == NnId::ParametersId);

    full_state_tree.appendChild(apvts, nullptr);

    // NEURAL NOTE STATE
    ValueTree unapplied_state;
    ValueTree pending_state;

    {
        const ScopedLock sl(mRestoredStatesLock);
        unapplied_state = mUnappliedState;
        pending_state = unapplied_state.isValid() ? unapplied_state : mPendingState;
    }

    if (unapplied_state.isValid()) {
        full_state_tree.appendChild(unapplied_state.getChildWithName(NnId::NeuralNoteStateId).createCopy(), nullptr);
    } else {
        // Update value tree with current state. While a session's audio loads, it still holds the
        // restored playhead and the player has none.
        if (!pending_state.isValid()) {
            mPlayer->saveStateToValueTree();
        }

        full_state_tree.appendChild(mValueTree, nullptr);
    }

    if (pending_state.isValid()) {
        for (const auto& id: {NnId::TranscriptionId, NnId::PartialTranscriptionId}) {
            if (const auto tree = pending_state.getChildWithName(id); tree.isValid()) {
                full_state_tree.appendChild(tree.createCopy(), nullptr);
            }
        }
    } else if (auto transcription_tree = mTranscriptionManager->createStateTree(); transcription_tree.isValid()) {
        full_state_tree.appendChild(transcription_tree, nullptr);
    }

    std::unique_ptr<XmlElement> xml(full_state_tree.createXml());

    if (xml != nullptr) {
        copyXmlToBinary(*xml, destData);
    }
}

void NeuralNoteAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    // Create an XmlElement from the binary data
    std::unique_ptr<XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

    if (xmlState == nullptr) {
        NnLogger::write(NnLogger::Level::Warning,
                        "NeuralNoteAudioProcessor: state rejected: not XML (" + String(sizeInBytes) + " bytes)");
        return;
    }

    // Convert XmlElement to ValueTree
    ValueTree full_state_tree = ValueTree::fromXml(*xmlState);

    if (!full_state_tree.isValid() || !full_state_tree.hasType(NnId::FullStateId)) {
        NnLogger::write(NnLogger::Level::Warning,
                        "NeuralNoteAudioProcessor: state rejected: unexpected root " + xmlState->getTagName());
        jassertfalse;
        return;
    }

    NnLogger::write(NnLogger::Level::Info,
                    "NeuralNoteAudioProcessor: restoring state: " + String(sizeInBytes) + " bytes, saved by "
                        + full_state_tree.getProperty(NnId::NeuralNoteVersionId).toString());

    ParameterHelpers::updateParametersFromState(full_state_tree.getChildWithName(NnId::ParametersId), mParams);

    const bool is_message_thread = MessageManager::existsAndIsCurrentThread();

    {
        // The state restored last wins, so this one also replaces one that is not applied yet.
        const ScopedLock sl(mRestoredStatesLock);
        mUnappliedState = is_message_thread ? ValueTree() : full_state_tree;
    }

    if (is_message_thread) {
        _applyState(full_state_tree);
    } else {
        triggerAsyncUpdate();
    }
}

void NeuralNoteAudioProcessor::handleAsyncUpdate()
{
    ValueTree state;

    {
        const ScopedLock sl(mRestoredStatesLock);
        state = mUnappliedState;
    }

    if (!state.isValid()) {
        return;
    }

    _applyState(state);

    // Only now, so that a session saved from another thread is never half restored.
    const ScopedLock sl(mRestoredStatesLock);

    if (mUnappliedState == state) {
        mUnappliedState = {};
    }
}

void NeuralNoteAudioProcessor::_applyState(const ValueTree& inFullState)
{
    // Starts loading the audio the notes belong to, unless it is there already.
    _updateValueTree(inFullState.getChildWithName(NnId::NeuralNoteStateId));

    if (getState() == LoadingAudio) {
        const ScopedLock sl(mRestoredStatesLock);
        mPendingState = inFullState;
        return;
    }

    _restoreTranscription(inFullState);
}

void NeuralNoteAudioProcessor::_restoreTranscription(const ValueTree& inFullState)
{
    mTranscriptionManager->restoreFromStateTree(inFullState);

    // Last: dropping a previous transcription rewinds the player.
    const double duration = mSourceAudioManager->getAudioSampleDuration();
    const double position = mValueTree.getProperty(NnId::PlayheadPositionSecId);
    mPlayer->setPlayheadPositionSeconds(jlimit(0.0, duration, position));
}

void NeuralNoteAudioProcessor::restorePendingState()
{
    ValueTree pending_state;

    {
        const ScopedLock sl(mRestoredStatesLock);
        pending_state = mPendingState;
    }

    if (!pending_state.isValid()) {
        return;
    }

    _restoreTranscription(pending_state);

    // Only now, so that a session saved from another thread always has the transcription.
    const ScopedLock sl(mRestoredStatesLock);

    if (mPendingState == pending_state) {
        mPendingState = {};
    }
}

bool NeuralNoteAudioProcessor::isRestoringTranscription() const
{
    const ScopedLock sl(mRestoredStatesLock);

    return getState() == LoadingAudio
           && (mPendingState.getChildWithName(NnId::TranscriptionId).isValid()
               || mPendingState.getChildWithName(NnId::PartialTranscriptionId).isValid());
}

void NeuralNoteAudioProcessor::clear()
{
    {
        const ScopedLock sl(mRestoredStatesLock);
        mPendingState = {};
    }

    mPlayer->reset();
    mSourceAudioManager->clear();
    mTranscriptionManager->clear();

    _setState(EmptyAudioAndMidiRegions);

    // Every clear path has to reset the view too, not just the clear button: a cancelled or failed
    // transcription otherwise leaves the audio region sized and scrolled for audio that is gone.
    if (auto* main_view = getNeuralNoteMainView()) {
        main_view->clear();
    }
}

void NeuralNoteAudioProcessor::clearTranscription()
{
    mPlayer->reset();
    mTranscriptionManager->clear();

    // Falls back to Empty rather than asserting: a run that failed before any audio was acquired
    // has nothing to go back to.
    _setState(mSourceAudioManager->getNumSamplesDownAcquired() > 0 ? AudioLoaded : EmptyAudioAndMidiRegions);

    // Re-sizes the audio region from the current sample count, which is unchanged here -- so this
    // is the same call as clear()'s and it leaves the waveform where it is.
    if (auto* main_view = getNeuralNoteMainView()) {
        main_view->clear();
    }
}

SourceAudioManager* NeuralNoteAudioProcessor::getSourceAudioManager() const
{
    return mSourceAudioManager.get();
}

Player* NeuralNoteAudioProcessor::getPlayer() const
{
    return mPlayer.get();
}

TranscriptionManager* NeuralNoteAudioProcessor::getTranscriptionManager() const
{
    return mTranscriptionManager.get();
}

InstrumentMixer* NeuralNoteAudioProcessor::getInstrumentMixer() const
{
    return mInstrumentMixer.get();
}

float NeuralNoteAudioProcessor::getParameterValue(ParameterHelpers::ParamIdEnum inParamId) const
{
    return ParameterHelpers::getUnmappedParamValue(mParams[inParamId]);
}

NeuralNoteMainView* NeuralNoteAudioProcessor::getNeuralNoteMainView() const
{
    auto* editor = dynamic_cast<NeuralNoteEditor*>(getActiveEditor());

    if (editor != nullptr) {
        return editor->getMainView();
    }

    return nullptr;
}

AudioProcessorValueTreeState& NeuralNoteAudioProcessor::getAPVTS()
{
    return mAPVTS;
}

ValueTree& NeuralNoteAudioProcessor::getValueTree()
{
    return mValueTree;
}

void NeuralNoteAudioProcessor::addListenerToStateValueTree(ValueTree::Listener* inListener)
{
    mValueTree.addListener(inListener);
}

void NeuralNoteAudioProcessor::removeListenerFromStateValueTree(ValueTree::Listener* inListener)
{
    mValueTree.removeListener(inListener);
}

void NeuralNoteAudioProcessor::_setState(State inState)
{
    if (mState.exchange(inState) != inState) {
        mStateBroadcaster.sendChangeMessage();
    }
}

ValueTree NeuralNoteAudioProcessor::_createDefaultValueTree()
{
    ValueTree default_value_tree(NnId::NeuralNoteStateId);

    for (const auto& [id, default_value]: NnId::OrderedStatePropertiesWithDefault) {
        default_value_tree.setProperty(id, default_value, nullptr);
    }

    return default_value_tree;
}

void NeuralNoteAudioProcessor::_updateValueTree(const ValueTree& inNewState)
{
    jassert(inNewState.getType() == NnId::NeuralNoteStateId);
    jassert(mValueTree.getNumProperties() == static_cast<int>(NnId::OrderedStatePropertiesWithDefault.size()));

    if (inNewState.isValid()) {
        // Set all properties from inNewState to mValueTree, ignoring extra ones if any.
        // If less, missing properties will be left as is.
        for (const auto& [prop_id, default_val]: NnId::OrderedStatePropertiesWithDefault) {
            if (inNewState.hasProperty(prop_id)) {
                mValueTree.setProperty(prop_id, inNewState.getProperty(prop_id), nullptr);
            }
        }

        // Children are not covered by the loop above, and the instrument mixer is one. Replaced
        // wholesale rather than merged: the saved set of instruments is the authority, and a stale
        // node left behind would keep muting an instrument the reloaded session no longer has.
        if (const auto saved_mixer = inNewState.getChildWithName(NnId::InstrumentMixerId); saved_mixer.isValid()) {
            mValueTree.removeChild(mValueTree.getChildWithName(NnId::InstrumentMixerId), nullptr);
            mValueTree.appendChild(saved_mixer.createCopy(), nullptr);
        }
    } else {
        jassertfalse;
    }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NeuralNoteAudioProcessor();
}
