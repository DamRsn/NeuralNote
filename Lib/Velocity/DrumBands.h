#ifndef DrumBands_h
#define DrumBands_h

#include <array>
#include <bitset>
#include <cstddef>

/**
 * Where each drum is heard in the spectrum. A table and nothing more: it never looks at the audio.
 *
 * The spectrum is cut into a few wide bands that touch but don't overlap, and a drum is described by
 * the ones it uses.
 */
namespace DrumBands
{
inline constexpr size_t COUNT = 6;

/** One value per band. */
using Powers = std::array<double, COUNT>;

/** A choice of bands, one bit each. */
using Set = std::bitset<COUNT>;

struct Range {
    double lowHz = 0.0;
    double highHz = 0.0;
};

/** What drums that sound alike have in common. */
struct Family {
    /** The bands that tell how hard it was hit. */
    Set measured;

    /** The bands where it is loud enough to get in the way of other drums. */
    Set covered;

    bool operator==(const Family&) const = default;
};

Range getRange(size_t inBand);

/** @param inKey A General MIDI percussion key. Any other gets the whole spectrum. */
const Family& getFamily(int inKey);
} // namespace DrumBands

#endif // DrumBands_h
