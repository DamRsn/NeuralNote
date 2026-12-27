#ifndef OnsetRise_h
#define OnsetRise_h

#include <algorithm>

/** Telling the sound that starts at an onset from what was already there. Shared by both level meters. */
namespace OnsetRise
{
/** -100 dBFS, under the quantisation noise of 16-bit audio. */
inline constexpr double SILENCE_POWER = 1e-10;

/**
 * Subtracting what sounded before never takes away more than 10 dB: older sounds decay, so the
 * spectrum before the onset overstates what is left of them after it.
 */
inline constexpr double MIN_KEPT_FRACTION = 0.1;

/** The part of the power inAfter, measured from the onset on, that was not there before it. */
inline double getAddedPower(double inBefore, double inAfter)
{
    return std::max(inAfter - inBefore, MIN_KEPT_FRACTION * inAfter);
}
} // namespace OnsetRise

#endif // OnsetRise_h
