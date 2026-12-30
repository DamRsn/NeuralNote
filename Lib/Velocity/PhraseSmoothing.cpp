#include "PhraseSmoothing.h"

#include <cmath>

namespace
{
// How much of a note's level comes from its surroundings. The rest is its own, so accents stay.
constexpr double SURROUNDINGS_WEIGHT = 0.3;

// Standard deviation of the Gaussian that weighs the notes around by their distance in time.
constexpr double SURROUNDINGS_SD_SECONDS = 0.5;

// Notes further away weigh about 1% of a note at the centre, or less.
constexpr double MAX_DISTANCE_SECONDS = 3.0 * SURROUNDINGS_SD_SECONDS;
} // namespace

std::vector<double> PhraseSmoothing::smooth(const std::vector<NoteLevel>& inNotes)
{
    std::vector<double> levels;
    levels.reserve(inNotes.size());

    // [first, end) are the notes within reach of the current one, both only ever moving forward.
    size_t first = 0;
    size_t end = 0;

    for (const auto& note: inNotes) {
        while (inNotes[first].onsetSeconds < note.onsetSeconds - MAX_DISTANCE_SECONDS) {
            ++first;
        }

        while (end < inNotes.size() && inNotes[end].onsetSeconds <= note.onsetSeconds + MAX_DISTANCE_SECONDS) {
            ++end;
        }

        double weighted_sum = 0.0;
        double total_weight = 0.0;

        for (size_t i = first; i < end; ++i) {
            const double distance = (inNotes[i].onsetSeconds - note.onsetSeconds) / SURROUNDINGS_SD_SECONDS;
            const double weight = std::exp(-0.5 * distance * distance);
            weighted_sum += weight * inNotes[i].levelDb;
            total_weight += weight;
        }

        const double surroundings = weighted_sum / total_weight;
        levels.push_back((1.0 - SURROUNDINGS_WEIGHT) * note.levelDb + SURROUNDINGS_WEIGHT * surroundings);
    }

    return levels;
}
