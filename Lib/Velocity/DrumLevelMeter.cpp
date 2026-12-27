#include "DrumLevelMeter.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "OnsetRise.h"

namespace
{
constexpr std::array<double, 1> WINDOWS = {DrumLevelMeter::WINDOW_SECONDS};

// A quarter of a window, so that an attack is never far from the centre of one.
constexpr double HOP_SECONDS = 0.25 * DrumLevelMeter::WINDOW_SECONDS;
constexpr int NUM_HOPS =
    static_cast<int>((DrumLevelMeter::LAST_START_SECONDS - DrumLevelMeter::FIRST_START_SECONDS) / HOP_SECONDS + 0.5);
} // namespace

DrumLevelMeter::DrumLevelMeter(std::span<const float> inSamples, double inSampleRate)
    : mSampleRate(inSampleRate)
    , mDurationSeconds(static_cast<double>(inSamples.size()) / inSampleRate)
    , mAnalyser(inSamples, inSampleRate, WINDOWS)
{
    for (size_t band = 0; band < DrumBands::COUNT; ++band) {
        mAudibleBands[band] = DrumBands::getRange(band).lowHz < 0.5 * inSampleRate;
    }
}

std::optional<DrumLevels::Reading> DrumLevelMeter::measure(const NoteEvent& inHit,
                                                           std::span<const NoteEvent* const> inNeighbours)
{
    const double onset = inHit.startTime;

    if (onset < 0.0 || onset >= mDurationSeconds) {
        return std::nullopt;
    }

    const auto measured = DrumBands::getFamily(inHit.pitch).measured & mAudibleBands;
    const auto uncovered = measured & ~_getCoveredByOthers(inHit, inNeighbours);

    DrumLevels::Reading reading;
    reading.isShared = uncovered.none();
    reading.bands = reading.isShared ? measured : uncovered;

    const auto before = _readBands(onset - SECONDS_BEFORE);

    // Each band keeps its own strongest moment: a drum's shell can peak later than its noise.
    for (int hop = 0; hop <= NUM_HOPS; ++hop) {
        const auto after = _readBands(onset + FIRST_START_SECONDS + hop * HOP_SECONDS);

        for (size_t band = 0; band < DrumBands::COUNT; ++band) {
            reading.powers[band] = std::max(reading.powers[band], OnsetRise::getAddedPower(before[band], after[band]));
        }
    }

    double total_power = 0.0;

    for (size_t band = 0; band < DrumBands::COUNT; ++band) {
        if (reading.bands[band]) {
            total_power += reading.powers[band];
        }
    }

    if (total_power < OnsetRise::SILENCE_POWER) {
        return std::nullopt;
    }

    return reading;
}

DrumBands::Set DrumLevelMeter::_getCoveredByOthers(const NoteEvent& inHit,
                                                   std::span<const NoteEvent* const> inNeighbours)
{
    const auto& own_family = DrumBands::getFamily(inHit.pitch);
    DrumBands::Set covered;

    for (const auto* other: inNeighbours) {
        const double distance = other->startTime - inHit.startTime;
        const auto& family = DrumBands::getFamily(other->pitch);

        // Two drums of one family are heard in the same bands, so there is nowhere better to look.
        if (distance >= -SECONDS_BEFORE && distance <= SECONDS_AFTER && family != own_family) {
            covered |= family.covered;
        }
    }

    return covered;
}

DrumBands::Powers DrumLevelMeter::_readBands(double inStartSeconds)
{
    const auto start_sample = static_cast<int64_t>(std::llround(inStartSeconds * mSampleRate));
    const auto& spectrum = mAnalyser.getSpectrum(0, start_sample);

    DrumBands::Powers powers {};

    for (size_t band = 0; band < DrumBands::COUNT; ++band) {
        const auto range = DrumBands::getRange(band);
        powers[band] = spectrum.sumBand(range.lowHz, range.highHz);
    }

    return powers;
}
