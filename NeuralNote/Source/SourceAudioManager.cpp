//
// Created by Damien Ronssin on 19.06.23.
//

#include <memory>

#include "SourceAudioManager.h"
#include "PluginProcessor.h"
#include "NnLogger.h"

SourceAudioManager::SourceAudioManager(NeuralNoteAudioProcessor* inProcessor)
    : mProcessor(inProcessor)
{
    mProcessor->addListenerToStateValueTree(this);
    jassert(mProcessor->getValueTree().hasProperty(NnId::SourceAudioNativeSrPathId));
}

SourceAudioManager::~SourceAudioManager()
{
    mProcessor->removeListenerFromStateValueTree(this);

    _cancelLoad();

    const bool finished = mLoadPool.removeAllJobs(true, 30000);
    jassertquiet(finished);

    cancelPendingUpdate();
}

void SourceAudioManager::prepareToPlay(double inSampleRate, int inSamplesPerBlock)
{
    if (mIsRecording.load()) {
        stopRecording();
    }

    mDownSampler.prepareToPlay(inSampleRate, inSamplesPerBlock, TRANSCRIPTION_SAMPLE_RATE);
    mInternalDownsampledBuffer.setSize(
        1, static_cast<int>(std::ceil(TRANSCRIPTION_SAMPLE_RATE / inSampleRate * inSamplesPerBlock)) + 5);

    // Against _applyLoad and clear, as a host can call this off the message thread.
    const ScopedLock sl(mProcessor->getCallbackLock());
    mSampleRate = inSampleRate;

    // Audio that is still loading is not here yet: _applyLoad compares the rates once it is.
    if (mSourceAudio.getNumSamples() > 0 && !juce::exactlyEqual(mSampleRate, mSourceAudioSampleRate)) {
        AudioBuffer<float> tmp_buffer;
        AudioUtils::resampleBuffer(mSourceAudio, tmp_buffer, mSourceAudioSampleRate, mSampleRate);
        mSourceAudio = std::move(tmp_buffer);
        mSourceAudioSampleRate = mSampleRate;
    }
}

namespace
{
// Logic reports a stale playhead position for the first blocks after the transport starts.
constexpr int NUM_SETTLING_BLOCKS = 2;

// Where the stages of a load end in its progress. The rest is resampling to the playback rate.
constexpr float DECODING_END = 0.4f;
constexpr float DOWNSAMPLING_END = 0.7f;
} // namespace

void SourceAudioManager::_tryCaptureHostTimeline()
{
    auto* playhead = mProcessor->getPlayHead();

    if (playhead == nullptr) {
        return;
    }

    const auto position = playhead->getPosition();

    if (!position.hasValue() || !position->getIsPlaying()) {
        return;
    }

    if (mNumPlayingBlocks++ < NUM_SETTLING_BLOCKS) {
        return;
    }

    const auto bpm = position->getBpm();

    if (!bpm.hasValue() || *bpm <= 0.0) {
        return;
    }

    const auto time_signature = position->getTimeSignature();
    const int numerator = time_signature.hasValue() ? time_signature->numerator : 4;
    const int denominator = time_signature.hasValue() ? time_signature->denominator : 4;

    const auto ppq = position->getPpqPosition();
    const auto ppq_last_bar = position->getPpqPositionOfLastBarStart();

    double offset_seconds = 0.0;

    if (ppq.hasValue() && ppq_last_bar.hasValue() && numerator > 0 && denominator > 0) {
        const double bar_seconds = (numerator * 4.0 / denominator) * 60.0 / *bpm;
        const double seconds_into_take = static_cast<double>(mNumSamplesAcquired.load()) / mSampleRate;

        // Where this bar started, in take time. Positive if the transport started after the take
        // did, so step back whole bars until the line is at or before the take's own zero.
        const double bar_start = seconds_into_take - (*ppq - *ppq_last_bar) * 60.0 / *bpm;

        offset_seconds = -(bar_start - std::ceil(bar_start / bar_seconds) * bar_seconds);
    }

    mExportStartOffsetSeconds.store(offset_seconds);
    mHostBpm.store(*bpm);
    mCapturedHostTimeline = true;
}

void SourceAudioManager::processBlock(const AudioBuffer<float>& inBuffer)
{
    if (mIsRecording) {
        ScopedLock sl(mWriterLock);

        if (!mCapturedHostTimeline) {
            // Before the count moves on, so the reference is where the take stands entering here.
            _tryCaptureHostTimeline();
        }

        // Write incoming audio to file at native sample rate
        bool result = mThreadedWriter->write(inBuffer.getArrayOfReadPointers(), inBuffer.getNumSamples());
        jassertquiet(result);
        mNumSamplesAcquired += static_cast<unsigned long long>(inBuffer.getNumSamples());

        // Downmix to mono and downsample to the rate the model expects, in one pass
        int num_samples_down = mDownSampler.processBlock(inBuffer.getArrayOfReadPointers(),
                                                         inBuffer.getNumChannels(),
                                                         mInternalDownsampledBuffer.getWritePointer(0),
                                                         inBuffer.getNumSamples());
        jassert(num_samples_down <= mInternalDownsampledBuffer.getNumSamples());

        // Write downsampled audio to file at downsampled sample rate
        bool result_down =
            mThreadedWriterDown->write(mInternalDownsampledBuffer.getArrayOfReadPointers(), num_samples_down);
        jassertquiet(result_down);

        mNumSamplesAcquiredDown += static_cast<unsigned long long>(num_samples_down);
        mDuration = static_cast<double>(mNumSamplesAcquiredDown) / TRANSCRIPTION_SAMPLE_RATE;
    }
}

void SourceAudioManager::startRecording()
{
    // The record button is only disabled once the state message arrives, so a click can still come in
    // while a file is loading.
    if (mProcessor->getState() != EmptyAudioAndMidiRegions) {
        return;
    }

    // Prepare files to be written
    bool dir_ready = NNFileUtils::ensureDirectoryExists(mRecordingsDir);
    jassertquiet(dir_ready);

    mDroppedFilename = "";

    const String prefix = NNFileUtils::RECORDING_FILENAME_PREFIX;
    String timestamp = Time::getCurrentTime().formatted("%Y-%m-%d_%H-%M-%S");

    mSourceFile = mRecordingsDir.getChildFile(prefix + timestamp + ".wav");
    mRecordedFileDown = mRecordingsDir.getChildFile(prefix + timestamp + "_downsampled.wav");

    size_t i = 1;

    while (mSourceFile.existsAsFile() || mRecordedFileDown.existsAsFile()) {
        mSourceFile = mRecordingsDir.getChildFile(prefix + timestamp + "_" + String(i) + ".wav");
        mRecordedFileDown = mRecordingsDir.getChildFile(prefix + timestamp + "_" + String(i) + "_downsampled.wav");
        i += 1;
    }

    Result file_creation_result = mSourceFile.create();
    Result file_creation_result_down = mRecordedFileDown.create();

    if (!file_creation_result.wasOk() || !file_creation_result_down.wasOk()) {
        mProcessor->clear();
        NnLogger::write(NnLogger::Level::Error, "SourceAudioManager: File creation for recording failed.");
        NativeMessageBox::showMessageBoxAsync(
            MessageBoxIconType::NoIcon, "Error", "File creation for recording failed.");
        return;
    }

    mFilesToDelete.push_back(mSourceFile);
    mFilesToDelete.push_back(mRecordedFileDown);

    // Init first writer at native sample rate (stereo)
    WavAudioFormat format;

    std::unique_ptr<OutputStream> stream = std::make_unique<FileOutputStream>(mSourceFile);
    auto wav_writer = format.createWriterFor(stream,
                                             AudioFormatWriterOptions()
                                                 .withSampleRate(mSampleRate)
                                                 .withNumChannels(std::min(mProcessor->getTotalNumInputChannels(), 2))
                                                 .withBitsPerSample(16));

    mWriterThread.startThread();
    mThreadedWriter = std::make_unique<AudioFormatWriter::ThreadedWriter>(wav_writer.release(), mWriterThread, 32768);

    // Init second writer at basic pitch sample rate (mono)
    WavAudioFormat format_down;

    std::unique_ptr<OutputStream> stream_down = std::make_unique<FileOutputStream>(mRecordedFileDown);
    auto wav_writer_down = format_down.createWriterFor(
        stream_down,
        AudioFormatWriterOptions().withSampleRate(TRANSCRIPTION_SAMPLE_RATE).withNumChannels(1).withBitsPerSample(16));

    mWriterThreadDown.startThread();
    mThreadedWriterDown =
        std::make_unique<AudioFormatWriter::ThreadedWriter>(wav_writer_down.release(), mWriterThreadDown, 32768);
    mDownSampler.reset();

    // setDataReceiver resets the receiver for us, which is what clears the peaks from the last take.
    mThreadedWriterDown->setDataReceiver(&mPeaksReceiver);

    mNumSamplesAcquired = 0;
    mNumSamplesAcquiredDown = 0;

    mExportStartOffsetSeconds = 0.0;
    mHostBpm = 0.0;
    mCapturedHostTimeline = false;
    mNumPlayingBlocks = 0;

    mIsRecording.store(true);
    mProcessor->setStateToRecording();

    NnLogger::write(NnLogger::Level::Info, "SourceAudioManager: recording started at " + String(mSampleRate) + " Hz");
}

void SourceAudioManager::stopRecording()
{
    if (!mIsRecording.load()) {
        return;
    }

    _endRecording();

    // Record then stop before a block came in: there is no audio to load, and going to AudioLoaded
    // would offer transport and transcription over an empty buffer.
    if (mNumSamplesAcquired == 0 || mNumSamplesAcquiredDown == 0) {
        mProcessor->clear();
        return;
    }

    const auto load = std::make_shared<Load>();
    load->file = mSourceFile;
    load->downsampledFile = mRecordedFileDown;

    mProcessor->getValueTree().setPropertyExcludingListener(
        this, NnId::SourceAudioNativeSrPathId, mSourceFile.getFullPathName(), nullptr);

    // The tempo the take was played to is the one to export it at, so the toolbar field follows it.
    if (const double host_bpm = mHostBpm.load(); host_bpm > 0.0) {
        mProcessor->getValueTree().setProperty(NnId::ExportTempoId, host_bpm, nullptr);
    }

    _startLoad(load);
}

void SourceAudioManager::_endRecording()
{
    {
        ScopedLock sl(mWriterLock);
        mIsRecording.store(false);
    }

    mThreadedWriter.reset();
    mThreadedWriterDown.reset();

    mWriterThread.stopThread(1000);
    mWriterThreadDown.stopThread(1000);

    NnLogger::write(NnLogger::Level::Info,
                    "SourceAudioManager: recording stopped after "
                        + String(static_cast<double>(mNumSamplesAcquiredDown) / TRANSCRIPTION_SAMPLE_RATE, 1) + " s");
}

bool SourceAudioManager::_canLoadFile() const
{
    const State state = mProcessor->getState();

    return state == EmptyAudioAndMidiRegions || state == LoadingAudio || state == AudioLoaded || state == Paused
           || state == PopulatedAudioAndMidiRegions;
}

bool SourceAudioManager::loadFile(const File& inFile)
{
    if (!_canLoadFile()) {
        jassertfalse;
        return false;
    }

    mProcessor->clear();

    mDroppedFilename = inFile.getFileNameWithoutExtension();
    mSourceFile = inFile;

    // Before the audio is there, so that a session saved meanwhile still names it.
    mProcessor->getValueTree().setPropertyExcludingListener(
        this, NnId::SourceAudioNativeSrPathId, inFile.getFullPathName(), nullptr);

    const auto load = std::make_shared<Load>();
    load->file = inFile;
    _startLoad(load);
    return true;
}

float SourceAudioManager::getLoadProgress() const
{
    const ScopedLock sl(mLoadLock);
    return mLoad != nullptr ? mLoad->progress.load() : 0.0f;
}

void SourceAudioManager::_runLoad(Load& ioLoad)
{
    const ScopeGuard signal_closed {[&ioLoad] { ioLoad.filesClosed.signal(); }};

    // Reports one stage as the given part of the whole load.
    const auto stage = [&ioLoad](float inStart, float inEnd) {
        return [&ioLoad, inStart, inEnd](float inProgress) {
            ioLoad.progress = jmap(inProgress, inStart, inEnd);
            return !ioLoad.isCancelled;
        };
    };
    const auto decoding = stage(0.0f, DECODING_END);

    if (!ioLoad.isDecoded) {
        const double start_ms = Time::getMillisecondCounterHiRes();

        if (!AudioUtils::loadAudioFile(ioLoad.file, ioLoad.sourceAudio, ioLoad.sourceAudioSampleRate, decoding)) {
            return;
        }

        const auto downsampled_audio = std::make_shared<AudioBuffer<float>>();

        if (ioLoad.isRecording()) {
            double downsampled_rate = 0.0;

            if (!AudioUtils::loadAudioFile(ioLoad.downsampledFile, *downsampled_audio, downsampled_rate, decoding)) {
                return;
            }

            jassert(juce::exactlyEqual(downsampled_rate, TRANSCRIPTION_SAMPLE_RATE));
        }

        ioLoad.filesClosed.signal();
        const double decoded_ms = Time::getMillisecondCounterHiRes();

        // Downmix and downsample to the rate the model expects, in one pass
        if (!ioLoad.isRecording()
            && !AudioUtils::resampleBufferToMono(ioLoad.sourceAudio,
                                                 *downsampled_audio,
                                                 ioLoad.sourceAudioSampleRate,
                                                 TRANSCRIPTION_SAMPLE_RATE,
                                                 stage(DECODING_END, DOWNSAMPLING_END))) {
            return;
        }

        ioLoad.waveformPeaks.buildFrom(
            {downsampled_audio->getReadPointer(0), static_cast<size_t>(downsampled_audio->getNumSamples())});
        ioLoad.downsampledSourceAudio = downsampled_audio;
        ioLoad.isDecoded = true;

        NnLogger::write(NnLogger::Level::Info,
                        "SourceAudioManager: loaded a " + ioLoad.file.getFileExtension()
                            + " file: " + String(ioLoad.sourceAudioSampleRate) + " Hz, "
                            + String(ioLoad.sourceAudio.getNumChannels()) + " channels, "
                            + String(ioLoad.sourceAudio.getNumSamples() / ioLoad.sourceAudioSampleRate, 1)
                            + " s, decoded in " + String(roundToInt(decoded_ms - start_ms)) + " ms, downsampled in "
                            + String(roundToInt(Time::getMillisecondCounterHiRes() - decoded_ms)) + " ms");
    }

    if (ioLoad.isCancelled || juce::exactlyEqual(ioLoad.sourceAudioSampleRate, ioLoad.playbackSampleRate)) {
        return;
    }

    AudioBuffer<float> resampled_audio;

    if (!AudioUtils::resampleBuffer(ioLoad.sourceAudio,
                                    resampled_audio,
                                    ioLoad.sourceAudioSampleRate,
                                    ioLoad.playbackSampleRate,
                                    stage(DOWNSAMPLING_END, 1.0f))) {
        return;
    }

    ioLoad.sourceAudio = std::move(resampled_audio);
    ioLoad.sourceAudioSampleRate = ioLoad.playbackSampleRate;
}

void SourceAudioManager::_startLoad(const std::shared_ptr<Load>& inLoad)
{
    inLoad->playbackSampleRate = mSampleRate;
    inLoad->isFinished = false;

    {
        const ScopedLock sl(mLoadLock);
        mLoad = inLoad;
    }

    mProcessor->setStateToLoadingAudio();

    mLoadPool.addJob([this, inLoad] {
        _runLoad(*inLoad);
        inLoad->isFinished = true;
        triggerAsyncUpdate();
    });
}

void SourceAudioManager::_cancelLoad()
{
    std::shared_ptr<Load> load;

    {
        const ScopedLock sl(mLoadLock);
        load = std::exchange(mLoad, nullptr);
    }

    if (load == nullptr) {
        return;
    }

    load->isCancelled = true;

    // The recorded files are about to be deleted, which Windows refuses while they are open. The file
    // of a restored session can be a recording too.
    if (NNFileUtils::isRecordingFile(load->file)) {
        load->filesClosed.wait();
    }
}

void SourceAudioManager::handleAsyncUpdate()
{
    std::shared_ptr<Load> load;

    {
        const ScopedLock sl(mLoadLock);

        // The update can come from a load that has been cancelled or replaced since.
        if (mLoad == nullptr || !mLoad->isFinished) {
            return;
        }

        load = std::exchange(mLoad, nullptr);
    }

    if (!_applyLoad(*load)) {
        _startLoad(load);
    }
}

bool SourceAudioManager::_applyLoad(Load& inLoad)
{
    if (!inLoad.isDecoded) {
        // The file of a restored session can be a recording, which clear would delete.
        if (!inLoad.isRecording()) {
            mFilesToDelete.clear();
        }

        mProcessor->clear();

        if (inLoad.isRecording()) {
            NnLogger::write(NnLogger::Level::Error, "SourceAudioManager: Could not load the recorded audio sample.");
            NativeMessageBox::showMessageBoxAsync(
                MessageBoxIconType::NoIcon, "Could not load the recorded audio sample.", "");
            return true;
        }

        NnLogger::write(NnLogger::Level::Warning,
                        "SourceAudioManager: Could not load the audio file (" + inLoad.file.getFileExtension() + ").");
        NativeMessageBox::showMessageBoxAsync(MessageBoxIconType::NoIcon,
                                              "Could not load the audio file.",
                                              "Check your file format (Accepted formats: "
                                                  + AudioUtils::getSupportedAudioFileExtensions().joinIntoString(", ")
                                                  + ").");
        return true;
    }

    {
        const ScopedLock sl(mProcessor->getCallbackLock());

        if (!juce::exactlyEqual(inLoad.sourceAudioSampleRate, mSampleRate)) {
            return false;
        }

        // A swap, so that nothing is freed under the lock.
        std::swap(mSourceAudio, inLoad.sourceAudio);
        mSourceAudioSampleRate = inLoad.sourceAudioSampleRate;
    }

    // Before the buffer they borrow from replaces the one the current peaks may borrow from.
    mWaveformPeaks.takeFrom(inLoad.waveformPeaks);
    mDownsampledSourceAudio = inLoad.downsampledSourceAudio;

    if (!inLoad.isRecording()) {
        mNumSamplesAcquiredDown = static_cast<unsigned long long>(mDownsampledSourceAudio->getNumSamples());
        mNumSamplesAcquired = static_cast<unsigned long long>(mSourceAudio.getNumSamples());
        mDuration = static_cast<double>(mNumSamplesAcquiredDown) / TRANSCRIPTION_SAMPLE_RATE;
    }

    sendChangeMessage();

    // No transcription yet: the user starts one from the piano roll, once they have had the
    // chance to pick which instruments it should look for.
    mProcessor->setStateToAudioLoaded();
    mProcessor->restorePendingState();
    return true;
}

void SourceAudioManager::clear()
{
    if (mIsRecording) {
        _endRecording();
    }

    _cancelLoad();

    // Before the buffers go: the peaks borrow mDownsampledSourceAudio rather than copying it.
    mWaveformPeaks.clear();

    AudioBuffer<float> old_source_audio;

    {
        const ScopedLock sl(mProcessor->getCallbackLock());
        std::swap(mSourceAudio, old_source_audio);
    }

    mDownsampledSourceAudio = std::make_shared<AudioBuffer<float>>();

    mNumSamplesAcquiredDown = 0;
    mNumSamplesAcquired = 0;
    mDuration = 0.0;

    mExportStartOffsetSeconds = 0.0;
    mHostBpm = 0.0;

    mDownSampler.reset();

    _deleteFilesToDelete();

    mProcessor->getValueTree().setPropertyExcludingListener(this, NnId::SourceAudioNativeSrPathId, String(), nullptr);

    mSourceFile = File();
    mRecordedFileDown = File();
    mDroppedFilename = "";

    sendChangeMessage();
}

void SourceAudioManager::PeaksReceiver::reset(int numChannels, double sampleRate, int64 totalSamplesInSource)
{
    ignoreUnused(numChannels, sampleRate, totalSamplesInSource);

    mOwner.mWaveformPeaks.clear();
}

void SourceAudioManager::PeaksReceiver::addBlock(int64 sampleNumberInSource,
                                                 const AudioBuffer<float>& newData,
                                                 int startOffsetInBuffer,
                                                 int numSamples)
{
    ignoreUnused(sampleNumberInSource);

    // Mono: this is the writer that runs at the transcription rate.
    mOwner.mWaveformPeaks.append({newData.getReadPointer(0, startOffsetInBuffer), static_cast<size_t>(numSamples)});

    mOwner.sendChangeMessage();
}

std::shared_ptr<const AudioBuffer<float>> SourceAudioManager::getDownsampledSourceAudioForTranscription() const
{
    // The caller reads channel 0 and nothing else, so a second channel here would be half the mix
    // silently thrown away rather than a harmless extra.
    jassert(mDownsampledSourceAudio->getNumChannels() <= 1);

    return mDownsampledSourceAudio;
}

AudioBuffer<float>& SourceAudioManager::getSourceAudioForPlayback()
{
    return mSourceAudio;
}

double SourceAudioManager::getSourceAudioSampleRate() const
{
    return mSourceAudioSampleRate;
}

String SourceAudioManager::getDroppedFilename() const
{
    return mDroppedFilename;
}

int SourceAudioManager::getNumSamplesDownAcquired() const
{
    return static_cast<int>(mNumSamplesAcquiredDown);
}

double SourceAudioManager::getAudioSampleDuration() const
{
    return mDuration;
}

const WaveformPeaks& SourceAudioManager::getWaveformPeaks() const
{
    return mWaveformPeaks;
}

void SourceAudioManager::valueTreePropertyChanged(ValueTree& treeWhosePropertyHasChanged, const Identifier& property)
{
    if (property == NnId::SourceAudioNativeSrPathId) {
        auto path = treeWhosePropertyHasChanged.getProperty(property).toString();

        if (path != mSourceFile.getFullPathName()) {
            // The audio stays during a recording or a transcription, so the state has to keep naming it.
            // A recording is only named once it has stopped.
            if (!_canLoadFile()) {
                const String current_path =
                    mProcessor->getState() == Recording ? String() : mSourceFile.getFullPathName();
                mProcessor->getValueTree().setPropertyExcludingListener(
                    this, NnId::SourceAudioNativeSrPathId, current_path, nullptr);
                return;
            }

            if (path.isEmpty()) {
                mProcessor->clear();
                return;
            }

            loadFile(File(path));

            // If loading state from recorded audio, add to files to delete on clear.
            if (NNFileUtils::isRecordingFile(mSourceFile)) {
                mRecordedFileDown =
                    mRecordingsDir.getChildFile(mSourceFile.getFileNameWithoutExtension() + "_downsampled.wav");
                mFilesToDelete.push_back(mSourceFile);
                mFilesToDelete.push_back(mRecordedFileDown);
                mDroppedFilename = "";
            }
        }
    }
}

void SourceAudioManager::_deleteFilesToDelete()
{
    for (auto& file: mFilesToDelete) {
        // Make sure we only ever delete files that have been recorded, not loaded from disk.
        if (NNFileUtils::isRecordingFile(file)) {
            bool res = file.deleteFile();
            jassertquiet(res);
        } else {
            jassertfalse;
        }
    }

    mFilesToDelete.clear();
}
