#ifndef VelocityCurve_h
#define VelocityCurve_h

#include <vector>

/**
 * Turns the levels of one instrument's notes into MIDI velocities. Pure maths: it knows nothing of
 * audio or of other instruments.
 */
namespace VelocityCurve
{
/**
 * The velocity of a note at its instrument's median level. The same as FIXED_NOTE_AMPLITUDE, so that
 * measuring the notes changes their contrast and not how loud the whole part is.
 */
inline constexpr int CENTRE_VELOCITY = 100;

/**
 * @param inLevelsDb Finite level of every measured note of one instrument, relative to any reference
 *                   they all share.
 * @return One velocity from 1 to 127 per note, in the same order.
 */
std::vector<int> toVelocities(const std::vector<double>& inLevelsDb);
} // namespace VelocityCurve

#endif // VelocityCurve_h
