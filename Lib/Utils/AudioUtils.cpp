//
// Created by Damien Ronssin on 09.03.23.
//

#include "AudioUtils.h"

// Declarations only: the implementation lives in the minimp3 target, so its
// warnings do not land on this file. See ThirdParty/minimp3/CMakeLists.txt.
#include "minimp3.h"
#include "minimp3_ex.h"

namespace AudioUtils
{
// Between two calls of a ProgressCallback.
static constexpr int CHUNK_SAMPLES = 1 << 18;

static bool reportProgress(const ProgressCallback& inOnProgress, float inProgress)
{
    return inOnProgress == nullptr || inOnProgress(inProgress);
}

/**
 * Averages the channels and resamples them into outBuffer, chunk by chunk.
 * @param ioResampler Prepared for blocks of CHUNK_SAMPLES.
 */
static bool resampleInChunks(Resampler& ioResampler,
                             std::vector<const float*> inChannels,
                             int inNumSamples,
                             float* outBuffer,
                             int inNumOutSamples,
                             const ProgressCallback& inOnProgress)
{
    ioResampler.reset();

    std::vector<float> resampled_chunk;
    int num_written = 0;

    for (int start = 0; start < inNumSamples; start += CHUNK_SAMPLES) {
        if (!reportProgress(inOnProgress, static_cast<float>(start) / static_cast<float>(inNumSamples))) {
            return false;
        }

        const int num_samples = std::min(CHUNK_SAMPLES, inNumSamples - start);
        resampled_chunk.resize(static_cast<size_t>(ioResampler.getNumOutSamplesOnNextProcessBlock(num_samples)));

        const int num_resampled = ioResampler.processBlock(
            inChannels.data(), static_cast<int>(inChannels.size()), resampled_chunk.data(), num_samples);

        // Rounding at each chunk can make the total a few samples longer or shorter than expected.
        const int num_to_write = std::min(num_resampled, inNumOutSamples - num_written);
        std::copy_n(resampled_chunk.data(), num_to_write, outBuffer + num_written);
        num_written += num_to_write;

        for (auto& channel: inChannels) {
            channel += num_samples;
        }
    }

    std::fill(outBuffer + num_written, outBuffer + inNumOutSamples, 0.0f);
    return true;
}

bool loadAudioFile(const juce::File& inFile,
                   AudioBuffer<float>& outBuffer,
                   double& outSampleRate,
                   const ProgressCallback& inOnProgress)
{
    if (inFile.hasFileExtension(".mp3")) {
        return _loadMP3File(inFile, outBuffer, outSampleRate, inOnProgress);
    }

    // Register different audio formats
    auto audio_format_manager = createAudioFormatManager();

    std::unique_ptr<juce::AudioFormatReader> format_reader;
    format_reader.reset(audio_format_manager->createReaderFor(inFile));

    // A WAV whose data chunk claims more bytes than the file has opens with no samples.
    if (!format_reader || format_reader->lengthInSamples <= 0)
        return false;

    // Get properties of input audio
    outSampleRate = format_reader->sampleRate;
    int num_source_samples = static_cast<int>(format_reader->lengthInSamples);
    int num_channels = (int) format_reader->numChannels;

    outBuffer.setSize(num_channels, num_source_samples);

    for (int start = 0; start < num_source_samples; start += CHUNK_SAMPLES) {
        if (!reportProgress(inOnProgress, static_cast<float>(start) / static_cast<float>(num_source_samples))) {
            return false;
        }

        const int num_samples = std::min(CHUNK_SAMPLES, num_source_samples - start);

        if (!format_reader->read(&outBuffer, start, num_samples, start, true, true)) {
            return false;
        }
    }

    return true;
}

StringArray getSupportedAudioFileExtensions()
{
    StringArray supported_extensions;
    supported_extensions.add(".mp3");

    auto audio_format_manager = createAudioFormatManager();
    for (auto& format: *audio_format_manager) {
        StringArray file_extensions = format->getFileExtensions();
        for (auto& extension: file_extensions) {
            supported_extensions.add(extension);
        }
    }

    return supported_extensions;
}

std::unique_ptr<AudioFormatManager> createAudioFormatManager()
{
    auto audio_format_manager = std::make_unique<AudioFormatManager>();
    audio_format_manager->registerFormat(new juce::WavAudioFormat, true);
    audio_format_manager->registerFormat(new juce::AiffAudioFormat, false);
    audio_format_manager->registerFormat(new juce::FlacAudioFormat, false);
    audio_format_manager->registerFormat(new juce::OggVorbisAudioFormat, false);
#if JUCE_MAC
    audio_format_manager->registerFormat(new juce::CoreAudioFormat(juce::CoreAudioFormat::StreamKind::kM4a), false);
#endif

    return audio_format_manager;
}

bool resampleBuffer(const AudioBuffer<float>& inBuffer,
                    AudioBuffer<float>& outBuffer,
                    double inSourceSampleRate,
                    double inTargetSampleRate,
                    const ProgressCallback& inOnProgress)
{
    if (juce::exactlyEqual(inSourceSampleRate, inTargetSampleRate)) {
        outBuffer.makeCopyOf(inBuffer);
        return true;
    }

    Resampler resampler;
    // Prepare resampler
    resampler.prepareToPlay(inSourceSampleRate, CHUNK_SAMPLES, inTargetSampleRate);
    auto num_expected_samples_after_resample = resampler.getNumOutSamplesOnNextProcessBlock(inBuffer.getNumSamples());

    outBuffer.setSize(inBuffer.getNumChannels(), num_expected_samples_after_resample);

    for (int ch = 0; ch < inBuffer.getNumChannels(); ch++) {
        const auto on_channel_progress = [&inOnProgress, &inBuffer, ch](float inProgress) {
            return reportProgress(
                inOnProgress, (static_cast<float>(ch) + inProgress) / static_cast<float>(inBuffer.getNumChannels()));
        };

        if (!resampleInChunks(resampler,
                              {inBuffer.getReadPointer(ch)},
                              inBuffer.getNumSamples(),
                              outBuffer.getWritePointer(ch),
                              num_expected_samples_after_resample,
                              on_channel_progress)) {
            return false;
        }
    }

    return true;
}

bool resampleBufferToMono(const AudioBuffer<float>& inBuffer,
                          AudioBuffer<float>& outBuffer,
                          double inSourceSampleRate,
                          double inTargetSampleRate,
                          const ProgressCallback& inOnProgress)
{
    const int num_channels = inBuffer.getNumChannels();

    if (num_channels < 1) {
        // Nothing to average. Caught here rather than left to divide by zero downstream.
        jassertfalse;
        outBuffer.setSize(1, 0);
        return false;
    }

    if (juce::exactlyEqual(inSourceSampleRate, inTargetSampleRate)) {
        outBuffer.setSize(1, inBuffer.getNumSamples());
        outBuffer.copyFrom(0, 0, inBuffer, 0, 0, inBuffer.getNumSamples());

        for (int ch = 1; ch < num_channels; ch++) {
            outBuffer.addFrom(0, 0, inBuffer, ch, 0, inBuffer.getNumSamples());
        }

        outBuffer.applyGain(1.0f / static_cast<float>(num_channels));
        return true;
    }

    Resampler resampler;
    resampler.prepareToPlay(inSourceSampleRate, CHUNK_SAMPLES, inTargetSampleRate);
    const auto num_expected_samples_after_resample =
        resampler.getNumOutSamplesOnNextProcessBlock(inBuffer.getNumSamples());

    outBuffer.setSize(1, num_expected_samples_after_resample);

    // Channels folded in as they are read.
    const auto* const* channels = inBuffer.getArrayOfReadPointers();

    return resampleInChunks(resampler,
                            {channels, channels + num_channels},
                            inBuffer.getNumSamples(),
                            outBuffer.getWritePointer(0),
                            num_expected_samples_after_resample,
                            inOnProgress);
}

bool _loadMP3File(const juce::File& inFile,
                  juce::AudioBuffer<float>& outBuffer,
                  double& outSampleRate,
                  const ProgressCallback& inOnProgress)
{
    // Read through JUCE rather than mp3dec_load: minimp3 opens paths with CreateFileA on Windows,
    // which misreads a UTF-8 path containing non-ASCII characters.
    juce::MemoryBlock data;
    if (!inFile.loadFileAsData(data)) {
        return false;
    }

    // Called per frame. Anything but zero stops the decoding.
    const auto on_frame = [](void* inUserData, size_t inFileSize, uint64_t inOffset, mp3dec_frame_info_t*) {
        const auto& on_progress = *static_cast<const ProgressCallback*>(inUserData);
        return reportProgress(on_progress, static_cast<float>(inOffset) / static_cast<float>(inFileSize)) ? 0
                                                                                                          : MP3D_E_USER;
    };

    mp3dec_t mp3d;
    mp3dec_file_info_t info {};
    int loadResult = mp3dec_load_buf(&mp3d,
                                     static_cast<const uint8_t*>(data.getData()),
                                     data.getSize(),
                                     &info,
                                     on_frame,
                                     const_cast<ProgressCallback*>(&inOnProgress));

    // minimp3 returns success with no channels when it finds no mp3 frame.
    if (loadResult || info.channels <= 0 || info.samples == 0) {
        free(info.buffer);
        return false;
    }

    const auto num_channels = static_cast<size_t>(info.channels);

    outBuffer.setSize(info.channels, static_cast<int>(info.samples / num_channels));

    for (size_t i = 0; i < info.samples; ++i) {
        size_t channel = i % num_channels;
        outBuffer.setSample((int) channel, static_cast<int>(i / num_channels), (float) info.buffer[i] / 32768.0f);
    }

    outSampleRate = static_cast<double>(info.hz);
    free(info.buffer);
    return true;
}

} // namespace AudioUtils