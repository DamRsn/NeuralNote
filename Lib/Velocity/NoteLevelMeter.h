#ifndef NoteLevelMeter_h
#define NoteLevelMeter_h

#include <array>
#include <optional>
#include <span>

#include "Harmonics.h"
#include "NoteEvent.h"
#include "SpectrumAnalyser.h"

/**
 * Measures how loud a pitched note sounds in the audio, from the power that appears at its
 * harmonics when it starts.
 */
class NoteLevelMeter
{
public:
    /** Window lengths, longest first, each half of the previous. */
    static constexpr std::array<double, 3> WINDOW_SECONDS = {0.256, 0.128, 0.064};

    /** Kept clear before the onset, which the transcription places on a 10 ms grid. */
    static constexpr double ONSET_GUARD_SECONDS = 0.010;

    /** How far after the onset the last window may start, to catch slow attacks. */
    static constexpr double MAX_ATTACK_SECONDS = 0.200;

    /** The part of the audio around an onset that a measurement can read. */
    static constexpr double SECONDS_BEFORE = ONSET_GUARD_SECONDS + WINDOW_SECONDS.front();
    static constexpr double SECONDS_AFTER = MAX_ATTACK_SECONDS + WINDOW_SECONDS.front();

    /**
     * @param inSamples Borrowed, must outlive this object.
     * @param inSampleRate In Hz.
     */
    NoteLevelMeter(std::span<const float> inSamples, double inSampleRate);

    /**
     * @param inNote A pitched note.
     * @param inNeighbours The other notes sounding from SECONDS_BEFORE before its onset to
     *                     SECONDS_AFTER after it. May include inNote itself, by address.
     * @return Its level in dB, on a scale shared by all pitches. Empty if there is nothing to
     *         measure: silence, a note outside the audio, or one above the Nyquist frequency.
     */
    std::optional<double> measure(const NoteEvent& inNote, std::span<const NoteEvent* const> inNeighbours);

private:
    /** What the transcription says about the surroundings of a note. */
    struct Context {
        Harmonics::Claims claims;

        /** The same key was already sounding just before the onset. */
        bool isRestruck = false;

        /** When the next note that shares harmonics with this one comes in, in seconds. */
        double nextCollisionTime = 0.0;
    };

    static size_t _chooseWindow(const NoteEvent& inNote);

    static Context
        _getContext(const NoteEvent& inNote, std::span<const NoteEvent* const> inNeighbours, double inWindowSeconds);

    /** Number of harmonics whose whole band is below the Nyquist frequency. */
    size_t _getNumMeasurableHarmonics(int inPitch, double inWindowSeconds) const;

    /** Power at each harmonic of inPitch, through the window starting at inStartSeconds. */
    Harmonics::Values _readHarmonics(int inPitch, size_t inNumHarmonics, size_t inWindowIndex, double inStartSeconds);

    double mSampleRate;
    double mDurationSeconds;
    SpectrumAnalyser mAnalyser;
};

#endif // NoteLevelMeter_h
