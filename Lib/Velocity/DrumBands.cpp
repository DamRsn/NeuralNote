#include "DrumBands.h"

namespace
{
using DrumBands::Family;
using DrumBands::Set;

// Each band is at least about as wide as the 125 Hz peak a 32 ms Hann window gives a steady tone.
constexpr std::array<DrumBands::Range, DrumBands::COUNT> RANGES = {{
    {30.0, 150.0}, // Kick and floor tom fundamentals
    {150.0, 400.0}, // Snare and tom shells
    {400.0, 1000.0}, // Overtones of the shells
    {1000.0, 2500.0}, // Claps, sticks, the chick of a pedal hat
    {2500.0, 5000.0}, // Snare wires, the lower part of hats
    {5000.0, 16000.0}, // Hats and cymbals
}};

constexpr Set LOW {1u << 0};
constexpr Set LOW_MID {1u << 1};
constexpr Set MID {1u << 2};
constexpr Set HIGH_MID {1u << 3};
constexpr Set HIGH {1u << 4};
constexpr Set TOP {1u << 5};

const Family KICK {.measured = LOW, .covered = LOW | LOW_MID};
const Family SNARE {.measured = LOW_MID | MID | HIGH_MID | HIGH, .covered = LOW_MID | MID | HIGH_MID | HIGH | TOP};
const Family LOW_TOM {.measured = LOW | LOW_MID | MID, .covered = LOW | LOW_MID | MID};
const Family HIGH_TOM {.measured = LOW_MID | MID, .covered = LOW_MID | MID};
const Family BLOCK {.measured = MID | HIGH_MID | HIGH, .covered = MID | HIGH_MID | HIGH};
const Family HAT {.measured = HIGH | TOP, .covered = HIGH_MID | HIGH | TOP};
const Family CYMBAL {.measured = HIGH_MID | HIGH | TOP, .covered = HIGH_MID | HIGH | TOP};
const Family UNKNOWN {.measured = Set().set(), .covered = Set().set()};
} // namespace

DrumBands::Range DrumBands::getRange(size_t inBand)
{
    return RANGES[inBand];
}

const DrumBands::Family& DrumBands::getFamily(int inKey)
{
    switch (inKey) {
        case 35: // Acoustic bass drum
        case 36: // Bass drum 1
            return KICK;

        case 37: // Side stick
        case 38: // Acoustic snare
        case 39: // Hand clap
        case 40: // Electric snare
            return SNARE;

        case 41: // Low floor tom
        case 43: // High floor tom
        case 45: // Low tom
            return LOW_TOM;

        case 47: // Low-mid tom
        case 48: // High-mid tom
        case 50: // High tom
        case 60: // High bongo
        case 61: // Low bongo
        case 62: // Mute high conga
        case 63: // Open high conga
        case 64: // Low conga
        case 65: // High timbale
        case 66: // Low timbale
            return HIGH_TOM;

        case 56: // Cowbell
        case 67: // High agogo
        case 68: // Low agogo
        case 75: // Claves
        case 76: // High wood block
        case 77: // Low wood block
            return BLOCK;

        case 42: // Closed hi-hat
        case 44: // Pedal hi-hat
        case 46: // Open hi-hat
        case 54: // Tambourine
        case 69: // Cabasa
        case 70: // Maracas
        case 73: // Short guiro
        case 74: // Long guiro
        case 80: // Mute triangle
        case 81: // Open triangle
            return HAT;

        case 49: // Crash cymbal 1
        case 51: // Ride cymbal 1
        case 52: // Chinese cymbal
        case 53: // Ride bell
        case 55: // Splash cymbal
        case 57: // Crash cymbal 2
        case 59: // Ride cymbal 2
            return CYMBAL;

        default:
            return UNKNOWN;
    }
}
