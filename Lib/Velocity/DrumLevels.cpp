#include "DrumLevels.h"

#include <algorithm>
#include <cmath>

#include "Median.h"
#include "OnsetRise.h"

namespace
{
/** Median power in a band over the hits read there. Hits that had it to themselves decide, if any did. */
double getTypicalPower(const std::vector<DrumLevels::Reading>& inReadings, size_t inBand)
{
    std::vector<double> own;
    std::vector<double> shared;

    for (const auto& reading: inReadings) {
        if (reading.bands[inBand]) {
            (reading.isShared ? shared : own).push_back(reading.powers[inBand]);
        }
    }

    if (own.empty() && shared.empty()) {
        return 0.0;
    }

    return median(own.empty() ? shared : own);
}

double sumPowers(const DrumBands::Powers& inPowers, DrumBands::Set inBands)
{
    double sum = 0.0;

    for (size_t band = 0; band < DrumBands::COUNT; ++band) {
        if (inBands[band]) {
            sum += inPowers[band];
        }
    }

    return std::max(sum, OnsetRise::SILENCE_POWER);
}
} // namespace

std::vector<double> DrumLevels::compare(const std::vector<Reading>& inReadings)
{
    DrumBands::Powers typical_powers {};

    for (size_t band = 0; band < DrumBands::COUNT; ++band) {
        typical_powers[band] = getTypicalPower(inReadings, band);
    }

    const bool has_own_readings =
        std::any_of(inReadings.begin(), inReadings.end(), [](const Reading& inReading) { return !inReading.isShared; });

    std::vector<double> levels;
    levels.reserve(inReadings.size());

    for (const auto& reading: inReadings) {
        const double power = sumPowers(reading.powers, reading.bands);
        const double level = 10.0 * std::log10(power / sumPowers(typical_powers, reading.bands));

        // Another drum can only add power, so a shared reading says how loud the hit was at most. Above
        // the usual level, that is no evidence of an accent.
        const bool is_inflated = reading.isShared && has_own_readings && level > 0.0;
        levels.push_back(is_inflated ? 0.0 : level);
    }

    return levels;
}
