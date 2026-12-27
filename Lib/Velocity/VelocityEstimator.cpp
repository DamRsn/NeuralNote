#include "VelocityEstimator.h"

#include <cmath>
#include <map>

#include "DrumLevelMeter.h"
#include "DrumLevels.h"
#include "NoteLevelMeter.h"
#include "NoteTimeline.h"
#include "PhraseSmoothing.h"
#include "VelocityCurve.h"

namespace
{
constexpr double MAX_VELOCITY = 127.0;

/** The measured notes of one instrument in onset order, with where each one goes in the result. */
struct InstrumentPart {
    std::vector<size_t> noteIndices;
    std::vector<PhraseSmoothing::NoteLevel> levels;
};

/** The measured hits of one drum in onset order, with where each one goes in the result. */
struct DrumPart {
    std::vector<size_t> noteIndices;
    std::vector<DrumLevels::Reading> readings;
};

/** What each note gets if it is not measured: only a drum hit's own amplitude can be a loudness. */
std::vector<double> getFallbackAmplitudes(const std::vector<NoteEvent>& inNotes)
{
    std::vector<double> amplitudes;
    amplitudes.reserve(inNotes.size());

    for (const auto& note: inNotes) {
        const bool keeps_amplitude = note.isDrum() && std::isfinite(note.amplitude);
        amplitudes.push_back(keeps_amplitude ? note.amplitude : VelocityCurve::CENTRE_VELOCITY / MAX_VELOCITY);
    }

    return amplitudes;
}

std::map<int, InstrumentPart>
    measurePitchedNotes(std::span<const float> inSamples, double inSampleRate, const std::vector<NoteEvent>& inNotes)
{
    std::map<int, InstrumentPart> parts;
    NoteLevelMeter meter(inSamples, inSampleRate);

    const auto measure_note = [&](size_t inNoteIndex, std::span<const NoteEvent* const> inNeighbours) {
        const auto& note = inNotes[inNoteIndex];

        if (const auto level = meter.measure(note, inNeighbours)) {
            auto& part = parts[note.program];
            part.noteIndices.push_back(inNoteIndex);
            part.levels.push_back({note.startTime, *level});
        }
    };

    NoteTimeline(inNotes, NoteTimeline::Kind::Pitched)
        .visit(NoteLevelMeter::SECONDS_BEFORE, NoteLevelMeter::SECONDS_AFTER, measure_note);

    return parts;
}

std::map<int, DrumPart>
    measureDrumHits(std::span<const float> inSamples, double inSampleRate, const std::vector<NoteEvent>& inNotes)
{
    std::map<int, DrumPart> parts;
    DrumLevelMeter meter(inSamples, inSampleRate);

    const auto measure_hit = [&](size_t inNoteIndex, std::span<const NoteEvent* const> inNeighbours) {
        const auto& hit = inNotes[inNoteIndex];

        if (const auto reading = meter.measure(hit, inNeighbours)) {
            auto& part = parts[hit.pitch];
            part.noteIndices.push_back(inNoteIndex);
            part.readings.push_back(*reading);
        }
    };

    NoteTimeline(inNotes, NoteTimeline::Kind::Drums)
        .visit(DrumLevelMeter::SECONDS_BEFORE, DrumLevelMeter::SECONDS_AFTER, measure_hit);

    return parts;
}

/** Centres one part's levels and writes them where its notes are. */
void writeAmplitudes(const std::vector<size_t>& inNoteIndices,
                     const std::vector<double>& inLevelsDb,
                     std::vector<double>& outAmplitudes)
{
    const auto velocities = VelocityCurve::toVelocities(inLevelsDb);

    for (size_t i = 0; i < velocities.size(); ++i) {
        outAmplitudes[inNoteIndices[i]] = velocities[i] / MAX_VELOCITY;
    }
}
} // namespace

std::vector<double> VelocityEstimator::estimate(std::span<const float> inSamples,
                                                double inSampleRate,
                                                const std::vector<NoteEvent>& inNotes,
                                                DrumHits inDrumHits)
{
    auto amplitudes = getFallbackAmplitudes(inNotes);

    if (inSamples.empty() || inNotes.empty() || !std::isfinite(inSampleRate) || inSampleRate <= 0.0) {
        return amplitudes;
    }

    for (const auto& [program, part]: measurePitchedNotes(inSamples, inSampleRate, inNotes)) {
        writeAmplitudes(part.noteIndices, PhraseSmoothing::smooth(part.levels), amplitudes);
    }

    if (inDrumHits == DrumHits::Measure) {
        for (const auto& [key, part]: measureDrumHits(inSamples, inSampleRate, inNotes)) {
            writeAmplitudes(part.noteIndices, DrumLevels::compare(part.readings), amplitudes);
        }
    }

    return amplitudes;
}
