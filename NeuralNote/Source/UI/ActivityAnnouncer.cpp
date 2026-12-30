//
// Speaks what the window shows happening, for screen reader users.
//

#include "ActivityAnnouncer.h"

#include "NnAccessibility.h"

ActivityAnnouncer::ActivityAnnouncer(NeuralNoteAudioProcessor& inProcessor, juce::Component& inSource)
    : mProcessor(inProcessor)
    , mSource(inSource)
    , mState(inProcessor.getState())
{
}

void ActivityAnnouncer::update()
{
    const State previous = mState;
    mState = mProcessor.getState();

    if (mState == Processing) {
        _announceProgress(previous != Processing, previous == Paused);
    } else if (mState != previous) {
        _announceStateChange(previous);
    }
}

void ActivityAnnouncer::_announceStateChange(State inPrevious)
{
    const bool was_transcribing = inPrevious == Processing || inPrevious == Paused;

    if (mState == Paused) {
        nn::accessibility::announce(mSource, "Transcription paused");
    } else if (mState == PopulatedAudioAndMidiRegions && was_transcribing) {
        const int num_notes = mProcessor.getInstrumentMixer()->getTotalNoteCount();
        nn::accessibility::announce(
            mSource, "Transcription finished, " + juce::String(num_notes) + (num_notes == 1 ? " note" : " notes"));
    } else if (mState == PopulatedAudioAndMidiRegions) {
        nn::accessibility::announce(mSource, "Transcription restored");
    } else if (mState == LoadingAudio) {
        nn::accessibility::announceAfterDialog(mSource, "Loading audio");
    } else if (mState == AudioLoaded && was_transcribing) {
        nn::accessibility::announce(mSource, "Transcription stopped");
    } else if (mState == AudioLoaded && inPrevious == PopulatedAudioAndMidiRegions) {
        nn::accessibility::announce(mSource, "Transcription cleared");
    } else if (mState == AudioLoaded) {
        nn::accessibility::announceAfterDialog(mSource,
                                               "Loaded " + mProcessor.getSourceAudioManager()->getDroppedFilename());
    } else if (mState == EmptyAudioAndMidiRegions) {
        nn::accessibility::announce(mSource, "Audio cleared");
    }
}

void ActivityAnnouncer::_announceProgress(bool inHasJustStarted, bool inIsResumed)
{
    const MuscriptorEngine::Progress progress = mProcessor.getTranscriptionManager()->getTranscriptionProgress();
    const int tenths = static_cast<int>(10.0f * std::max(0.0f, progress.fraction));

    if (inHasJustStarted || progress.phase != mPhase) {
        const juce::String phase =
            progress.phase == MuscriptorEngine::Phase::LoadingModel ? "Loading model" : "Transcribing";
        nn::accessibility::announce(mSource, inIsResumed ? "Resumed, " + phase.toLowerCase() : phase);
    } else if (progress.phase == MuscriptorEngine::Phase::Transcribing && tenths > mTenths && tenths < 10) {
        nn::accessibility::announce(mSource, juce::String(10 * tenths) + "%");
    }

    mPhase = progress.phase;
    mTenths = tenths;
}
