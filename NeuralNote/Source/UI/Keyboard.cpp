//
// Created by Damien Ronssin on 10.03.23.
//

#include "Keyboard.h"

#include "NnFonts.h"
#include "NnLook.h"

namespace
{
/** How far the key column falls back while the roll beside it is empty. */
constexpr float DIMMED_ALPHA = 0.4f;
} // namespace

Keyboard::Keyboard()
    : KeyboardComponentBase(juce::KeyboardComponentBase::Orientation::verticalKeyboardFacingRight)
{
    setAvailableRange(MIN_MIDI_NOTE, MAX_MIDI_NOTE);

    setBlackNoteWidthProportion(0.58f);
    setBlackNoteLengthProportion(0.65f);
    setKeyWidth(nn::metrics::pianoKeyHeight);

    // Zoomed in, the keyboard is taller than its column, and JUCE puts its own scroll arrows over
    // the keys. They are drawn as nothing (drawUpDownButton) and narrowed to a sliver rather than
    // turned off: setScrollButtonsVisible(false) also pins the view to the bottom of the range,
    // which would take the scrolling with it.
    setScrollButtonWidth(1);

    // Only a picture of the piano roll's rows, whose scroll arrows would be nameless Tab stops.
    setAccessible(false);

    for (auto* child: getChildren()) {
        child->setWantsKeyboardFocus(false);
    }
}

void Keyboard::setDisplayedRange(const PianoRollRange::DisplayRange& inRange)
{
    // setAvailableRange is a no-op when nothing changes, but it is also what moves the visible
    // window, so it is worth not calling it on every mixer message.
    if (inRange != getDisplayedRange()) {
        setAvailableRange(inRange.lowNote, inRange.highNote);
    }
}

PianoRollRange::DisplayRange Keyboard::getDisplayedRange() const
{
    return {getRangeStart(), getRangeEnd()};
}

void Keyboard::setWhiteKeyHeight(float inHeightPx)
{
    if (juce::approximatelyEqual(inHeightPx, getKeyWidth())) {
        return;
    }

    // Zooming holds the middle of the view still. Without this, zooming in walks the view down to
    // the bottom of the range, because that is where JUCE keeps the scroll position anchored.
    const int centre_note = getLowestVisibleKey() + _visibleSemitones() / 2;

    setKeyWidth(inHeightPx);
    setLowestVisibleKey(centre_note - _visibleSemitones() / 2);

    // setKeyWidth only lays this component out again. The piano roll reads its geometry from here
    // and listens for change messages, so without this the two would disagree until something else
    // happened to send one.
    sendChangeMessage();
}

int Keyboard::_visibleSemitones() const
{
    if (getKeyWidth() <= 0.0f) {
        return nn::zoom::minVisibleSemitones;
    }

    // Height over one white key's height is white keys, and there are twelve semitones to seven of
    // those.
    return juce::roundToInt(static_cast<float>(getHeight()) / getKeyWidth()
                            * static_cast<float>(nn::zoom::semitonesPerOctave)
                            / static_cast<float>(nn::zoom::whiteKeysPerOctave));
}

void Keyboard::scrollByWheel(const MouseEvent& inEvent, const MouseWheelDetails& inWheel)
{
    mouseWheelMove(inEvent, inWheel);
}

void Keyboard::drawKeyboardBackground(Graphics& g, Rectangle<float> area)
{
    g.setColour(nn::colours::bgGutter);
    g.fillRect(area);

    g.setColour(nn::colours::divStrong);
    g.fillRect(area.removeFromRight(1.0f));
}

void Keyboard::setDimmed(bool inIsDimmed)
{
    if (inIsDimmed != mIsDimmed) {
        mIsDimmed = inIsDimmed;
        repaint();
    }
}

void Keyboard::setLitKeys(const LitKeys& inLitKeys)
{
    for (int note = getRangeStart(); note <= getRangeEnd(); note++) {
        const auto index = static_cast<std::size_t>(note);

        if (inLitKeys[index] != mLitKeys[index]) {
            repaint(getRectangleForKey(note).getSmallestIntegerContainer());
        }
    }

    mLitKeys = inLitKeys;
}

void Keyboard::mouseDown(const MouseEvent& inEvent)
{
    _setPressedKey(_getPlayableKeyAt(inEvent.position));
}

void Keyboard::mouseDrag(const MouseEvent& inEvent)
{
    _setPressedKey(_getPlayableKeyAt(inEvent.position));
}

void Keyboard::mouseUp(const MouseEvent& inEvent)
{
    ignoreUnused(inEvent);
    _setPressedKey(std::nullopt);
}

void Keyboard::_setPressedKey(std::optional<int> inNote)
{
    if (inNote == mPressedKey) {
        return;
    }

    mPressedKey = inNote;

    if (mPressedKey.has_value()) {
        if (onKeyPressed != nullptr) {
            onKeyPressed(*mPressedKey);
        }
    } else if (onKeyReleased != nullptr) {
        onKeyReleased();
    }
}

std::optional<int> Keyboard::_getPlayableKeyAt(Point<float> inPosition)
{
    const int note = getNoteAndVelocityAtPosition(inPosition).note;

    return note >= 0 && !mIsDimmed ? std::optional(note) : std::nullopt;
}

void Keyboard::_fillKey(Graphics& g, int inNote, Rectangle<float> inArea, Colour inUnlitColour) const
{
    const auto& colours = mLitKeys[static_cast<std::size_t>(inNote)];

    if (colours.empty()) {
        g.setColour(inUnlitColour);
        g.fillRect(inArea);
        return;
    }

    const float part_width = inArea.getWidth() / static_cast<float>(colours.size());

    for (const Colour& colour: colours) {
        g.setColour(colour);
        g.fillRect(inArea.removeFromLeft(part_width));
    }
}

Colour Keyboard::_keyColour(Colour inColour) const
{
    // Blended into an opaque colour rather than drawn translucent: black keys overlap white keys,
    // and translucent ones would let the gaps between white keys show through.
    return mIsDimmed ? nn::colours::bgGutter.interpolatedWith(inColour, DIMMED_ALPHA) : inColour;
}

void Keyboard::drawWhiteKey(int midiNoteNumber, Graphics& g, Rectangle<float> area)
{
    // A 1 px gap along the bottom edge, which is what separates one key from the next: the design
    // has no key outlines, so the background showing through is the only divider.
    _fillKey(
        g, midiNoteNumber, area.withTrimmedBottom(1.0f).withTrimmedRight(1.0f), _keyColour(nn::colours::keyWhite));

    if (midiNoteNumber % 12 == 0) {
        const int octave_number = midiNoteNumber / 12 - 1;

        g.setColour(_keyColour(nn::colours::keyLabel));
        g.setFont(nn::fonts::scaleLabel());
        g.drawText("C" + String(octave_number),
                   area.withTrimmedLeft(getBlackNoteLength()).withTrimmedRight(5.0f),
                   juce::Justification::centredRight);
    }
}

void Keyboard::drawBlackKey(int midiNoteNumber, Graphics& g, Rectangle<float> area)
{
    _fillKey(g, midiNoteNumber, area.withTrimmedBottom(1.0f), _keyColour(nn::colours::keyBlack));
}

void Keyboard::drawUpDownButton(Graphics& g, int w, int h, bool isMouseOver, bool isButtonPressed, bool movesOctavesUp)
{
    ignoreUnused(g, w, h, isMouseOver, isButtonPressed, movesOctavesUp);
}
