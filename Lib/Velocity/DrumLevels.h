#ifndef DrumLevels_h
#define DrumLevels_h

#include <vector>

#include "DrumBands.h"

/**
 * Compares the hits of one drum with each other. Pure maths, no audio.
 *
 * Which bands a hit is read in depends on what was struck with it, so the hits of one drum can't be
 * compared on their total power. Each is held against what that drum usually has in the same bands.
 */
namespace DrumLevels
{
/** The power one hit brought in. */
struct Reading {
    DrumBands::Powers powers {};

    /** The bands to read it in, at least one. */
    DrumBands::Set bands;

    /** Another drum struck with it reaches into all of those bands, so part of the power may be its. */
    bool isShared = false;
};

/**
 * @param inReadings Every measured hit of one drum.
 * @return One level in dB per hit, in the same order, near 0 for a typical one.
 */
std::vector<double> compare(const std::vector<Reading>& inReadings);
} // namespace DrumLevels

#endif // DrumLevels_h
