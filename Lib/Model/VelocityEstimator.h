//
// Created for issue #209: per-note velocity estimated from the source audio.
//

#ifndef VelocityEstimator_h
#define VelocityEstimator_h

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

#include "TranscriptionConstants.h"

/**
 * Estimates a velocity-like amplitude for a transcribed note from the source audio at its onset.
 *
 * The model emits no velocity, so the level of the audio around each note's attack stands in for
 * one: the RMS of a short window starting at the onset, measured against a stable whole-file
 * reference level and compressed into the 0-1 amplitude range NoteEvent carries. A note at the
 * reference level gets amplitude 1; quieter attacks scale down from there. Silence, an empty
 * window, or a missing reference fall back to FIXED_NOTE_AMPLITUDE, so a note the estimator
 * cannot judge keeps the velocity every note used to get.
 *
 * The estimate depends only on the samples, the note's times, and the reference, so streamed,
 * final, resumed, and restored notes all agree.
 */
namespace VelocityEstimator
{

// The attack window: long enough to measure a level, short enough to belong to this note rather
// than the next one. A note shorter than the window (a drum hit is 10 ms) is measured over its
// whole length, with a floor so a very short note still gets a few samples.
static constexpr double ATTACK_WINDOW_SECONDS = 0.08;
static constexpr double MIN_WINDOW_SECONDS = 0.01;

// Frames for the reference level, and the percentile taken from them. A percentile rather than
// the maximum frame keeps one transient spike from setting the level for the whole file.
static constexpr double REFERENCE_FRAME_SECONDS = 0.05;
static constexpr double REFERENCE_PERCENTILE = 0.95;

// Below this RMS a window counts as silence: there is no attack to measure.
static constexpr double SILENCE_RMS = 1.0e-7;

// The quietest amplitude a note may carry. MIDI velocity 0 is a note-off, so an estimated note
// must never round down to it.
static constexpr double MIN_AMPLITUDE = 1.0 / 127.0;

inline double windowRms(std::span<const float> inSamples, std::size_t inStart, std::size_t inEnd)
{
    if (inStart >= inEnd || inStart >= inSamples.size()) {
        return 0.0;
    }

    inEnd = std::min(inEnd, inSamples.size());

    double sum_squares = 0.0;

    for (std::size_t i = inStart; i < inEnd; ++i) {
        const double sample = static_cast<double>(inSamples[i]);
        sum_squares += sample * sample;
    }

    return std::sqrt(sum_squares / static_cast<double>(inEnd - inStart));
}

/** The whole-file level note amplitudes are measured against. 0 for silence or no samples. */
inline double referenceLevel(std::span<const float> inSamples, double inSampleRate = TRANSCRIPTION_SAMPLE_RATE)
{
    if (inSamples.empty() || inSampleRate <= 0.0) {
        return 0.0;
    }

    const std::size_t frame = std::max<std::size_t>(1, static_cast<std::size_t>(REFERENCE_FRAME_SECONDS * inSampleRate));

    std::vector<double> levels;
    levels.reserve(inSamples.size() / frame + 1);

    for (std::size_t start = 0; start < inSamples.size(); start += frame) {
        levels.push_back(windowRms(inSamples, start, start + frame));
    }

    std::sort(levels.begin(), levels.end());

    const std::size_t index = static_cast<std::size_t>(REFERENCE_PERCENTILE * static_cast<double>(levels.size() - 1));
    return levels[index];
}

/**
 * The amplitude for a note running from inOnset to inOffset seconds, measured against
 * inReference (from referenceLevel). Falls back to FIXED_NOTE_AMPLITUDE when the window holds
 * no measurable attack.
 */
inline double estimateAmplitude(std::span<const float> inSamples,
                                double inOnset,
                                double inOffset,
                                double inReference,
                                double inSampleRate = TRANSCRIPTION_SAMPLE_RATE)
{
    if (inSamples.empty() || inSampleRate <= 0.0 || inReference <= SILENCE_RMS || !std::isfinite(inOnset)) {
        return FIXED_NOTE_AMPLITUDE;
    }

    const double window_seconds = std::max(MIN_WINDOW_SECONDS, std::min(ATTACK_WINDOW_SECONDS, inOffset - inOnset));
    const auto start = static_cast<std::size_t>(std::max(0.0, inOnset * inSampleRate));
    const auto end = start + static_cast<std::size_t>(window_seconds * inSampleRate);

    const double rms = windowRms(inSamples, start, end);

    if (rms <= SILENCE_RMS) {
        return FIXED_NOTE_AMPLITUDE;
    }

    // Compressed mapping: the reference level maps to 1, and each 40 dB below it divides the
    // amplitude by ten, so ordinary playing dynamics spread across the velocity range instead
    // of collapsing to the bottom of it.
    const double decibels = 20.0 * std::log10(rms / inReference);
    return std::clamp(std::pow(10.0, decibels / 40.0), MIN_AMPLITUDE, 1.0);
}

} // namespace VelocityEstimator

#endif // VelocityEstimator_h
