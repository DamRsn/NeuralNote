#include "NoteLevelMeter.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "OnsetRise.h"

namespace
{
// Semitones are far enough apart from here up for a window half as long.
constexpr int SHORT_WINDOW_MIN_PITCH = 60;

// A window needs this many periods of the fundamental to keep neighbouring harmonics apart: two half
// lobes of a Hann window take four, the rest is for tuning.
constexpr double MIN_PERIODS_PER_WINDOW = 5.0;

constexpr double HOP_SECONDS = 0.050;

// Under 1% of a Hann window's energy lies in an outer eighth, so what only sounds there is ignored.
constexpr double WINDOW_EDGE_FRACTION = 0.125;

bool isSounding(const NoteEvent& inNote, double inStartSeconds, double inEndSeconds)
{
    return inNote.startTime < inEndSeconds && inNote.endTime > inStartSeconds;
}
} // namespace

NoteLevelMeter::NoteLevelMeter(std::span<const float> inSamples, double inSampleRate)
    : mSampleRate(inSampleRate)
    , mDurationSeconds(static_cast<double>(inSamples.size()) / inSampleRate)
    , mAnalyser(inSamples, inSampleRate, WINDOW_SECONDS)
{
}

std::optional<double> NoteLevelMeter::measure(const NoteEvent& inNote, std::span<const NoteEvent* const> inNeighbours)
{
    const double onset = inNote.startTime;

    if (onset < 0.0 || onset >= mDurationSeconds) {
        return std::nullopt;
    }

    const size_t window_index = _chooseWindow(inNote);
    const double window_seconds = WINDOW_SECONDS[window_index];
    const double edge_seconds = WINDOW_EDGE_FRACTION * window_seconds;
    const size_t num_harmonics = _getNumMeasurableHarmonics(inNote.pitch, window_seconds);
    const Context context = _getContext(inNote, inNeighbours, window_seconds);

    // A key struck again restarts the same string or air column: its earlier sound is replaced, not
    // added to.
    Harmonics::Values before {};

    if (!context.isRestruck) {
        before =
            _readHarmonics(inNote.pitch, num_harmonics, window_index, onset - ONSET_GUARD_SECONDS - window_seconds);
    }

    double strongest_power = 0.0;

    for (int hop = 0; hop * HOP_SECONDS <= MAX_ATTACK_SECONDS; ++hop) {
        const double start = onset + hop * HOP_SECONDS;
        const bool is_past_note = start + 0.5 * window_seconds > inNote.endTime;
        const bool reaches_collision = start + window_seconds - edge_seconds > context.nextCollisionTime;

        if (hop > 0 && (is_past_note || reaches_collision)) {
            break;
        }

        const auto after = _readHarmonics(inNote.pitch, num_harmonics, window_index, start);
        double power = 0.0;

        for (size_t harmonic = 0; harmonic < num_harmonics; ++harmonic) {
            const double added = OnsetRise::getAddedPower(before[harmonic], after[harmonic]);
            power += added * context.claims.getShare(harmonic);
        }

        strongest_power = std::max(strongest_power, power);
    }

    if (strongest_power < OnsetRise::SILENCE_POWER) {
        return std::nullopt;
    }

    double expected_power = 0.0;

    for (size_t harmonic = 0; harmonic < num_harmonics; ++harmonic) {
        expected_power += Harmonics::getExpectedPower(harmonic);
    }

    // High notes have fewer harmonics below the Nyquist frequency, which must not make them quieter.
    return 10.0 * std::log10(strongest_power / expected_power);
}

size_t NoteLevelMeter::_chooseWindow(const NoteEvent& inNote)
{
    const double min_seconds = MIN_PERIODS_PER_WINDOW / Harmonics::getFrequencyHz(inNote.pitch, 0);
    const double note_seconds = inNote.endTime - inNote.startTime;

    size_t index = inNote.pitch < SHORT_WINDOW_MIN_PITCH ? 0 : 1;

    while (index + 1 < WINDOW_SECONDS.size() && WINDOW_SECONDS[index] > note_seconds
           && WINDOW_SECONDS[index + 1] >= min_seconds) {
        ++index;
    }

    return index;
}

NoteLevelMeter::Context NoteLevelMeter::_getContext(const NoteEvent& inNote,
                                                    std::span<const NoteEvent* const> inNeighbours,
                                                    double inWindowSeconds)
{
    const double onset = inNote.startTime;
    const double edge_seconds = WINDOW_EDGE_FRACTION * inWindowSeconds;
    const double after_start = onset + edge_seconds;
    const double after_end = onset + inWindowSeconds - edge_seconds;
    const double before_end = onset - ONSET_GUARD_SECONDS;
    const double before_start = before_end - inWindowSeconds;

    Context context {Harmonics::Claims(inNote.pitch, inWindowSeconds), false, std::numeric_limits<double>::infinity()};

    const auto is_same_key = [&inNote](const NoteEvent& inOther) {
        return inOther.pitch == inNote.pitch && inOther.program == inNote.program;
    };

    for (const auto* other: inNeighbours) {
        if (other != &inNote && is_same_key(*other)
            && isSounding(*other, before_start + edge_seconds, before_end - edge_seconds)) {
            context.isRestruck = true;
        }
    }

    for (const auto* other: inNeighbours) {
        if (other == &inNote) {
            continue;
        }

        if (isSounding(*other, after_start, after_end)) {
            // A note well under way before the onset is in the spectrum that gets subtracted, if one is.
            const bool is_subtracted = !context.isRestruck && other->startTime < before_start + 0.5 * inWindowSeconds;

            // One key sounds once, so another note on it is the same sound and takes no share.
            if (!is_subtracted && !is_same_key(*other)) {
                context.claims.add(other->pitch);
            }
        } else if (other->startTime >= after_end && context.claims.collidesWith(other->pitch)) {
            context.nextCollisionTime = std::min(context.nextCollisionTime, other->startTime);
        }
    }

    return context;
}

size_t NoteLevelMeter::_getNumMeasurableHarmonics(int inPitch, double inWindowSeconds) const
{
    size_t count = 0;

    while (count < Harmonics::COUNT) {
        const double frequency = Harmonics::getFrequencyHz(inPitch, count);

        if (frequency + Harmonics::getBandHalfWidthHz(frequency, inWindowSeconds) >= 0.5 * mSampleRate) {
            break;
        }

        ++count;
    }

    return count;
}

Harmonics::Values
    NoteLevelMeter::_readHarmonics(int inPitch, size_t inNumHarmonics, size_t inWindowIndex, double inStartSeconds)
{
    const auto start_sample = static_cast<int64_t>(std::llround(inStartSeconds * mSampleRate));
    const auto& spectrum = mAnalyser.getSpectrum(inWindowIndex, start_sample);

    Harmonics::Values powers {};

    for (size_t harmonic = 0; harmonic < inNumHarmonics; ++harmonic) {
        const double frequency = Harmonics::getFrequencyHz(inPitch, harmonic);
        const double half_width = Harmonics::getBandHalfWidthHz(frequency, WINDOW_SECONDS[inWindowIndex]);
        powers[harmonic] = spectrum.sumBand(frequency - half_width, frequency + half_width);
    }

    return powers;
}
