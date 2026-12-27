//
// Created by Damien Ronssin on 10.03.23.
//

#ifndef Keyboard_h
#define Keyboard_h

#include <array>
#include <functional>
#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "PianoRollRange.h"
#include "TranscriptionConstants.h"

/**
 * The key column left of the piano roll, and the roll's vertical geometry with it: every lane the
 * roll draws is measured off this component, so restricting the range here is what restricts the
 * roll.
 */
class Keyboard : public KeyboardComponentBase
{
public:
    Keyboard();

    /** Narrows the keyboard to the octaves worth showing. See PianoRollRange for what those are. */
    void setDisplayedRange(const PianoRollRange::DisplayRange& inRange);

    PianoRollRange::DisplayRange getDisplayedRange() const;

    /**
     * Sets one white key's height, which is the piano roll's vertical zoom: every lane the roll
     * draws is measured off this component, so this is the only place the zoom has to land.
     */
    void setWhiteKeyHeight(float inHeightPx);

    /** Holds the keys back while the roll beside them has nothing in it. */
    void setDimmed(bool inIsDimmed);

    /** The colours each MIDI note's key is lit in, side by side. None leaves the key as it is. */
    using LitKeys = std::array<std::vector<Colour>, 128>;

    /** Replaces the lit keys, and repaints those that changed. */
    void setLitKeys(const LitKeys& inLitKeys);

    /**
     * Called with the MIDI note of the key the mouse goes down on, then of each one it is dragged to
     * without a release in between. Not while the keys are dimmed.
     */
    std::function<void(int)> onKeyPressed;

    /** Called when the mouse goes up, or is dragged off the keys. */
    std::function<void()> onKeyReleased;

    void mouseDown(const MouseEvent& inEvent) override;

    void mouseDrag(const MouseEvent& inEvent) override;

    void mouseUp(const MouseEvent& inEvent) override;

    /**
     * Scrolls the visible window by a wheel gesture the roll received rather than this component.
     * Both halves of the pitch axis have to move together, and JUCE's own handler is what gives
     * the scroll sub-key precision.
     */
    void scrollByWheel(const MouseEvent& inEvent, const MouseWheelDetails& inWheel);

private:
    void drawKeyboardBackground(Graphics& g, Rectangle<float> area) override;

    void drawWhiteKey(int midiNoteNumber, Graphics& g, Rectangle<float> area) override;

    void drawBlackKey(int midiNoteNumber, Graphics& g, Rectangle<float> area) override;

    /** Nothing: the design has no scroll arrows over the keys, and the wheel is how the view moves. */
    void drawUpDownButton(
        Graphics& g, int w, int h, bool isMouseOver, bool isButtonPressed, bool movesOctavesUp) override;

    /** How many semitones fit in the column at the current key height. */
    int _visibleSemitones() const;

    Colour _keyColour(Colour inColour) const;

    /** Makes one key the pressed one, or none, and reports it if that is a change. */
    void _setPressedKey(std::optional<int> inNote);

    /** @return The key at a position, if there is one and the keys are not dimmed. */
    std::optional<int> _getPlayableKeyAt(Point<float> inPosition);

    /** Fills a key with the colours it is lit in, or with inUnlitColour. */
    void _fillKey(Graphics& g, int inNote, Rectangle<float> inArea, Colour inUnlitColour) const;

    bool mIsDimmed = false;

    LitKeys mLitKeys;

    std::optional<int> mPressedKey;
};

#endif // Keyboard_h
