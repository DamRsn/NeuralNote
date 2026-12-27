#ifndef DrumLevelMeter_h
#define DrumLevelMeter_h

#include <optional>
#include <span>

#include "DrumBands.h"
#include "DrumLevels.h"
#include "NoteEvent.h"
#include "SpectrumAnalyser.h"

/** Measures the power a drum hit brings into the bands where that drum is heard. */
class DrumLevelMeter
{
public:
    /** Short enough to follow an attack, long enough for two periods of a low kick. */
    static constexpr double WINDOW_SECONDS = 0.032;

    /**
     * Kept clear before the onset. Drums rise so fast that a window catching even the start of the
     * attack would take most of the hit away, so this allows for an onset placed two 10 ms steps late.
     */
    static constexpr double ONSET_GUARD_SECONDS = 0.020;

    /** The first window is centred on the onset, for hits that came a little before it. */
    static constexpr double FIRST_START_SECONDS = -0.5 * WINDOW_SECONDS;

    /** The last one starts here, for late hits and for drums that take a moment to speak. */
    static constexpr double LAST_START_SECONDS = 0.024;

    /** The part of the audio around an onset that a measurement can read. */
    static constexpr double SECONDS_BEFORE = ONSET_GUARD_SECONDS + WINDOW_SECONDS;
    static constexpr double SECONDS_AFTER = LAST_START_SECONDS + WINDOW_SECONDS;

    /**
     * @param inSamples Borrowed, must outlive this object.
     * @param inSampleRate In Hz.
     */
    DrumLevelMeter(std::span<const float> inSamples, double inSampleRate);

    /**
     * @param inHit A drum hit.
     * @param inNeighbours The other drum hits around it, at least those starting from SECONDS_BEFORE
     *                     before its onset to SECONDS_AFTER after it. May include inHit itself.
     * @return What it brought in. Empty if there is nothing to measure: silence, a hit outside the
     *         audio, or a drum heard only above the Nyquist frequency.
     */
    std::optional<DrumLevels::Reading> measure(const NoteEvent& inHit, std::span<const NoteEvent* const> inNeighbours);

private:
    /** The bands covered by drums of other families struck close enough to inHit to be read with it. */
    static DrumBands::Set _getCoveredByOthers(const NoteEvent& inHit, std::span<const NoteEvent* const> inNeighbours);

    /** Power in every band, through the window starting at inStartSeconds. */
    DrumBands::Powers _readBands(double inStartSeconds);

    double mSampleRate;
    double mDurationSeconds;

    /** The bands that lie at least partly below the Nyquist frequency. */
    DrumBands::Set mAudibleBands;

    SpectrumAnalyser mAnalyser;
};

#endif // DrumLevelMeter_h
