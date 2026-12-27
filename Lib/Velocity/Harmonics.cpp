#include "Harmonics.h"

#include <cmath>

namespace
{
// Covers a recording tuned away from 440 Hz, vibrato, and the stretched upper harmonics of strings,
// while staying clear of the next semitone.
constexpr double TUNING_TOLERANCE_CENTS = 40.0;

// The first zeros of a Hann window's spectrum are at this over the window's length.
constexpr double HANN_HALF_LOBE_CYCLES = 2.0;

// Power falls as 1 / n^3, or 9 dB per octave: between bowed or reed-like tones (about 6) and struck
// or plucked ones (about 12).
constexpr double POWER_ROLL_OFF_EXPONENT = 3.0;
} // namespace

namespace Harmonics
{
double getFrequencyHz(int inPitch, size_t inHarmonic)
{
    return 440.0 * std::exp2((inPitch - 69) / 12.0) * static_cast<double>(inHarmonic + 1);
}

double getExpectedPower(size_t inHarmonic)
{
    return std::pow(static_cast<double>(inHarmonic + 1), -POWER_ROLL_OFF_EXPONENT);
}

double getBandHalfWidthHz(double inFrequencyHz, double inWindowSeconds)
{
    static const double tolerance_ratio = std::exp2(TUNING_TOLERANCE_CENTS / 1200.0) - 1.0;

    return inFrequencyHz * tolerance_ratio + HANN_HALF_LOBE_CYCLES / inWindowSeconds;
}

Claims::Claims(int inPitch, double inWindowSeconds)
{
    for (size_t harmonic = 0; harmonic < COUNT; ++harmonic) {
        const double frequency = getFrequencyHz(inPitch, harmonic);

        // The other harmonic is itself half a lobe wide, and none of it may reach into the band.
        mFrequenciesHz[harmonic] = frequency;
        mReachesHz[harmonic] = getBandHalfWidthHz(frequency, inWindowSeconds) + HANN_HALF_LOBE_CYCLES / inWindowSeconds;
    }
}

bool Claims::collidesWith(int inOtherPitch) const
{
    for (size_t other_harmonic = 0; other_harmonic < COUNT; ++other_harmonic) {
        const double other_frequency = getFrequencyHz(inOtherPitch, other_harmonic);

        for (size_t harmonic = 0; harmonic < COUNT; ++harmonic) {
            if (_collides(harmonic, other_frequency)) {
                return true;
            }
        }
    }

    return false;
}

void Claims::add(int inOtherPitch)
{
    for (size_t other_harmonic = 0; other_harmonic < COUNT; ++other_harmonic) {
        const double other_frequency = getFrequencyHz(inOtherPitch, other_harmonic);

        for (size_t harmonic = 0; harmonic < COUNT; ++harmonic) {
            if (_collides(harmonic, other_frequency)) {
                mOthersPower[harmonic] += getExpectedPower(other_harmonic);
            }
        }
    }
}

double Claims::getShare(size_t inHarmonic) const
{
    const double own_power = getExpectedPower(inHarmonic);

    return own_power / (own_power + mOthersPower[inHarmonic]);
}

bool Claims::_collides(size_t inHarmonic, double inOtherFrequencyHz) const
{
    return std::abs(mFrequenciesHz[inHarmonic] - inOtherFrequencyHz) < mReachesHz[inHarmonic];
}
} // namespace Harmonics
