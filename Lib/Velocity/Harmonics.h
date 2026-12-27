#ifndef Harmonics_h
#define Harmonics_h

#include <array>
#include <cstddef>

/**
 * Where the harmonics of a note lie, how strong they are expected to be, and how other notes
 * share them. Pure arithmetic on pitches: nothing here looks at the audio.
 *
 * Harmonics are indexed from 0, the fundamental.
 */
namespace Harmonics
{
/** Most of the energy of a pitched note is in these, and higher ones drown in other notes. */
inline constexpr size_t COUNT = 8;

/** One value per harmonic. */
using Values = std::array<double, COUNT>;

/** Frequency in Hz of a harmonic of a MIDI pitch, in equal temperament at A4 = 440 Hz. */
double getFrequencyHz(int inPitch, size_t inHarmonic);

/** Expected power of a harmonic relative to the fundamental's. */
double getExpectedPower(size_t inHarmonic);

/** Half-width in Hz of the band that holds a harmonic at inFrequencyHz, seen through a Hann window. */
double getBandHalfWidthHz(double inFrequencyHz, double inWindowSeconds);

/** How the power at one note's harmonics divides between it and others, built up one other note at a time. */
class Claims
{
public:
    Claims(int inPitch, double inWindowSeconds);

    /** True if any harmonic of inOtherPitch falls too close to one of this note's to be told apart. */
    bool collidesWith(int inOtherPitch) const;

    /** Gives inOtherPitch its part of the power at the harmonics it has in common with this note. */
    void add(int inOtherPitch);

    /**
     * This note's part, 0-1, of the power found at a harmonic, if every claimant was equally loud
     * and had the expected harmonic strengths.
     */
    double getShare(size_t inHarmonic) const;

private:
    bool _collides(size_t inHarmonic, double inOtherFrequencyHz) const;

    Values mFrequenciesHz {};
    Values mReachesHz {};
    Values mOthersPower {};
};
} // namespace Harmonics

#endif // Harmonics_h
