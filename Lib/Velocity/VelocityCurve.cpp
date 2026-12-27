#include "VelocityCurve.h"

#include <algorithm>
#include <cmath>

#include "Median.h"

namespace
{
// 40 dB, about what separates a piano's softest and loudest notes, over 100 velocity steps.
constexpr double VELOCITY_PER_DB = 2.5;

// With this many notes, deviations from the median count half: the median itself is uncertain.
constexpr double HALF_TRUST_NUM_NOTES = 4.0;
} // namespace

std::vector<int> VelocityCurve::toVelocities(const std::vector<double>& inLevelsDb)
{
    if (inLevelsDb.empty()) {
        return {};
    }

    const double centre = median(inLevelsDb);
    const auto num_notes = static_cast<double>(inLevelsDb.size());
    const double velocity_per_db = VELOCITY_PER_DB * num_notes / (num_notes + HALF_TRUST_NUM_NOTES);

    std::vector<int> velocities;
    velocities.reserve(inLevelsDb.size());

    for (double level: inLevelsDb) {
        const double velocity = CENTRE_VELOCITY + velocity_per_db * (level - centre);
        velocities.push_back(static_cast<int>(std::lround(std::clamp(velocity, 1.0, 127.0))));
    }

    return velocities;
}
