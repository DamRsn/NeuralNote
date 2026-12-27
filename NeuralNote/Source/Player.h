//
// Created by Damien Ronssin on 11.06.23.
//

#ifndef Player_h
#define Player_h

#include <atomic>
#include <cstdint>
#include <optional>

#include <JuceHeader.h>

#include "InstrumentSynth.h"
#include "RmsMeter.h"
#include "SynthController.h"

class NeuralNoteAudioProcessor;

class Player : public ValueTree::Listener
{
public:
    explicit Player(NeuralNoteAudioProcessor* inProcessor);

    ~Player() override;

    void prepareToPlay(double inSampleRate, int inSamplesPerBlock);

    void processBlock(AudioBuffer<float>& inAudioBuffer, MidiBuffer& outMidiBuffer);

    bool isPlaying() const;

    void setPlayingState(bool inIsPlaying);

    /** Stops the transport and rewinds to the start, keeping the transcription. */
    void returnToStart();

    /** Drops the transcription's playback state as well as rewinding. For the clear paths. */
    void reset();

    /**
     * Sets the new playhead position (in seconds).
     * Nothing is performed if inNewPosition is out of bounds (less than 0 or larger than audio length available)
     * @param inNewPosition New playhead position in seconds
     */
    void setPlayheadPositionSeconds(double inNewPosition);

    double getPlayheadPositionSeconds() const;

    /**
     * Plays one note on the internal synth until stopAudition, replacing the one before, whether
     * the transport is playing or not. Not sent to the MIDI output. Message thread.
     * @param inNote Its program can also be InstrumentSynth::KEYBOARD_PROGRAM.
     */
    void startAudition(const NoteEvent& inNote);

    /** Ends the note startAudition started, once it has lasted MIN_AUDITION_SECONDS. */
    void stopAudition();

    SynthController* getSynthController() const;

    InstrumentSynth* getInstrumentSynth() const;

    /**
     * @return The plugin's own output over the last window, as a mean square: the synth plus the
     *         source audio playback, which is what the master meter shows. Message thread.
     */
    float getMasterMeterMeanSquare() const { return mMasterMeanSquare.load(std::memory_order_relaxed); }

    /**
     * @return A counter bumped once per block. Tells "silent" apart from "not being called" -- a
     *         bypassed or suspended plugin never reaches processBlock, and the levels it published
     *         last would otherwise stay on screen.
     */
    std::uint32_t getMeterFrameCount() const { return mMeterFrame.load(std::memory_order_relaxed); }

    void saveStateToValueTree();

private:
    /** The note to audition, small enough for the audio thread to read it whole from one atomic. */
    struct AuditionRequest {
        float velocity = 0.0f;
        std::uint8_t pitch = 0;
        std::uint8_t program = 0;
        std::uint8_t count = 0; // Tells a request from the one before, even for the same note.
        bool isHeld = false;
    };

    // compare_exchange compares bytes, so there must be no padding among them.
    static_assert(sizeof(AuditionRequest) == 8);
    static_assert(std::atomic<AuditionRequest>::is_always_lock_free);

    void valueTreePropertyChanged(ValueTree& treeWhosePropertyHasChanged, const Identifier& property) override;

    /** Starts and ends the note startAudition asked for. Audio thread, before the synth's block. */
    void _renderAudition(const AuditionRequest& inRequest, int inNumSamples);

    void _setGains(float inMix, float inMasterGainDb);

    std::atomic<bool> mIsPlaying = false;
    NeuralNoteAudioProcessor* mProcessor;

    std::unique_ptr<SynthController> mSynthController;
    std::unique_ptr<InstrumentSynth> mSynth;

    AudioBuffer<float> mInternalBuffer;

    RmsMeter mMasterMeter;
    std::atomic<float> mMasterMeanSquare {0.0f};
    std::atomic<std::uint32_t> mMeterFrame {0};

    double mPlayheadTime = 0;
    double mSampleRate = 44100;

    float mGainSourceAudio = 0;
    float mGainSynth = 0;
    float mMasterGain = 1;

    bool mShouldOutputMidi = false;
    bool mWasOutputtingMidi = false;

    std::atomic<bool> mShouldLoop = false;

    // A stop or a seek asking the synth to go quiet, consumed by the next block. Needed on top of
    // the scheduler's note-offs because the synth ignores those for drums, which are one-shot.
    std::atomic<bool> mShouldSilenceSynth = false;

    // A trackpad tap goes down and up within a few milliseconds.
    static constexpr double MIN_AUDITION_SECONDS = 0.2;

    std::atomic<AuditionRequest> mAuditionRequest {AuditionRequest {}};

    // Message thread only.
    std::uint8_t mAuditionCount = 0;

    // Audio thread only: the count of the last request seen, the note sounding because of it, and what
    // is left of the time it has to last.
    std::uint8_t mLastAuditionCount = 0;
    std::optional<SynthEvent> mAuditionedNote;
    int mNumAuditionSamplesLeft = 0;
};

#endif // Player_h
