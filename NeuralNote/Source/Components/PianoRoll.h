//
// Created by Damien Ronssin on 10.03.23.
//

#ifndef PianoRoll_h
#define PianoRoll_h

#include <optional>
#include <span>

#include <JuceHeader.h>

#include "Keyboard.h"
#include "NoteEvent.h"
#include "NoteInfoLabel.h"
#include "Playhead.h"
#include "PluginProcessor.h"
#include "TranscriptionConstants.h"

class PianoRoll
    : public Component
    , public ChangeListener
{
public:
    PianoRoll(NeuralNoteAudioProcessor* inProcessor, Keyboard& keyboard, double inBaseNumPixelsPerSecond);

    ~PianoRoll() override;

    void resized() override;

    void paint(Graphics& g) override;

    void changeListenerCallback(ChangeBroadcaster* source) override;

    /** Sounds the note under the mouse until mouseUp. Moves the playhead there if there is none. */
    void mouseDown(const MouseEvent& event) override;

    void mouseUp(const MouseEvent& event) override;

    void mouseMove(const MouseEvent& event) override;

    void mouseExit(const MouseEvent& event) override;

    /** To be called whenever the transcription's notes may have changed. */
    void notesChanged();

    void setZoomLevel(double inZoomLevel);

    /** Whether a lit key is split into its instruments' colours, rather than all being of one colour. */
    void setKeysLitPerInstrument(bool inPerInstrument) { mKeysLitPerInstrument = inPerInstrument; }

    bool areKeysLitPerInstrument() const { return mKeysLitPerInstrument; }

    /** Hides the playhead while the transcribe button is the thing to look at. */
    void updateEnablements();

private:
    /** A copy, as the transcription replaces its notes while they are on screen. */
    struct HoveredNote {
        NoteEvent note;
        Rectangle<float> bounds;
    };

    /** Repaints only the sliver the playhead swept, for the same reason AudioRegion does. */
    void _onVBlankCallback();

    float _timeToPixel(float inTime) const;

    float _pixelToTime(float inPixel) const;

    /**
     * Compute rectangle y start and height to draw inNote on piano roll
     * @param inNote Midi note
     * @return Rectangle y start and height
     */
    std::pair<float, float> _getNoteHeightAndWidthPianoRoll(int inNote) const;

    /**
     * Top limit of note on keyboard.
     * @param inNote
     * @return
     */
    float _noteTopY(int inNote) const;

    /** Bottom limit of note on keyboard
     *
     * @param inNote
     * @return
     */
    float _noteBottomY(int inNote) const;

    static bool _isWhiteKey(int inNote);

    float _getNoteWidth(int inNote) const;

    void _drawLanes(Graphics& g) const;

    void _drawNotes(Graphics& g) const;

    /** @return Where a note is drawn, or nothing if it is not. */
    std::optional<Rectangle<float>> _getNoteBounds(const NoteEvent& inNote) const;

    /** @return The notes that can be on screen at a time: all those that are, and a few around. */
    std::span<const NoteEvent> _getNotesNear(double inTime) const;

    /** @return The note drawn at a position, the topmost one among audible notes and then among muted ones. */
    std::optional<HoveredNote> _findNoteAt(Point<float> inPosition) const;

    /** Outlines and names the note at a position, or none without one. */
    void _updateHover(std::optional<Point<float>> inPosition);

    /** The same for wherever the mouse is now, for when it is the notes that moved. */
    void _refreshHover();

    void _placeNoteLabel(const HoveredNote& inHovered, Point<float> inMousePosition);

    void _startAudition(const NoteEvent& inNote);

    void _stopAudition();

    /** Lights the keys of the auditioned note and, while playing, of the audible ones under the playhead. */
    void _updateLitKeys();

    Colour _getLitKeyColour(int inProgram) const;

    /** Shades the stretch a running transcription has not reached yet. Nothing while idle. */
    void _drawTranscriptionFrontier(Graphics& g) const;

    const double mBaseNumPixelsPerSecond;
    double mZoomLevel = 1.0;

    Keyboard& mKeyboard;
    NeuralNoteAudioProcessor* mProcessor;

    Playhead mPlayhead;

    /** Length on screen of the longest note, in seconds. */
    double mLongestNoteSeconds = 0.0;

    std::optional<HoveredNote> mHoveredNote;
    NoteInfoLabel mNoteLabel;

    std::optional<NoteEvent> mAuditionedNote;

    bool mKeysLitPerInstrument = true;

    VBlankAttachment mVBlankAttachment;

    int mLastPlayheadX = 0;
};

#endif // PianoRoll_h
