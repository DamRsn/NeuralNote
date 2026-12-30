//
// Created by Damien Ronssin on 10.03.23.
//

#include "PianoRoll.h"

#include <algorithm>
#include <set>
#include <utility>

#include "NnFonts.h"
#include "NnGlobalSettings.h"
#include "NnLook.h"

namespace
{
constexpr float NOTE_CORNER = 2.0f;
constexpr float ONSET_EDGE_WIDTH = 2.0f;

// Velocity shades a note's colour: FIXED_NOTE_AMPLITUDE is the instrument's own, quieter notes sink
// towards the background and louder ones towards white. The colour stays opaque, as transparency is
// what marks a muted instrument.
constexpr double DARKEST_NOTE_AMPLITUDE = 50.0 / 127.0; // and everything below
constexpr float DARKEST_NOTE_BLEND = 0.65f;
constexpr float BRIGHTEST_NOTE_BLEND = 0.5f;

constexpr float HOVER_OUTLINE_WIDTH = 1.5f;

/** Space between a note and its label. */
constexpr int NOTE_LABEL_GAP = 6;

/** How far a muted instrument's notes fall back. */
constexpr float MUTED_NOTE_ALPHA = 0.16f;

// A drum hit carries the library's 10 ms floor rather than a measured release, so at its real
// length it draws as a sliver. Widened for drawing only -- the note vector keeps the offset.
constexpr double DRUM_MIN_DRAWN_SECONDS = 0.1;

/** How far the lane stripes fall back while there is nothing drawn on them. */
constexpr float EMPTY_LANE_ALPHA = 0.55f;

/** When a note ends on screen, which for a drum hit is later than in the transcription. */
double getDrawnEndTime(const NoteEvent& inNote)
{
    return inNote.isDrum() ? std::max(inNote.endTime, inNote.startTime + DRUM_MIN_DRAWN_SECONDS) : inNote.endTime;
}

Colour shadeByVelocity(Colour inColour, double inAmplitude)
{
    if (inAmplitude < FIXED_NOTE_AMPLITUDE) {
        const double depth = (FIXED_NOTE_AMPLITUDE - inAmplitude) / (FIXED_NOTE_AMPLITUDE - DARKEST_NOTE_AMPLITUDE);
        return inColour.interpolatedWith(nn::colours::bgRoot,
                                         DARKEST_NOTE_BLEND * static_cast<float>(jmin(1.0, depth)));
    }

    const double height = (inAmplitude - FIXED_NOTE_AMPLITUDE) / (1.0 - FIXED_NOTE_AMPLITUDE);
    return inColour.interpolatedWith(Colours::white, BRIGHTEST_NOTE_BLEND * static_cast<float>(jmin(1.0, height)));
}
} // namespace

PianoRoll::PianoRoll(NeuralNoteAudioProcessor* inProcessor, Keyboard& keyboard, double inBaseNumPixelsPerSecond)
    : mBaseNumPixelsPerSecond(inBaseNumPixelsPerSecond)
    , mKeyboard(keyboard)
    , mProcessor(inProcessor)
    , mPlayhead(inProcessor, inBaseNumPixelsPerSecond)
    , mVBlankAttachment(this, [this]() { _onVBlankCallback(); })
{
    mKeyboard.addChangeListener(this);
    mProcessor->getInstrumentMixer()->addChangeListener(this);

    mPlayhead.setDrawTriangle(false);
    addAndMakeVisible(mPlayhead);
    addChildComponent(mNoteLabel);

    mKeyboard.onKeyPressed = [this](int inPitch) {
        _startAudition(
            {.pitch = inPitch, .amplitude = FIXED_NOTE_AMPLITUDE, .program = InstrumentSynth::KEYBOARD_PROGRAM});
    };

    mKeyboard.onKeyReleased = [this] { _stopAudition(); };
}

PianoRoll::~PianoRoll()
{
    _stopAudition();

    mKeyboard.onKeyPressed = nullptr;
    mKeyboard.onKeyReleased = nullptr;

    mProcessor->getInstrumentMixer()->removeChangeListener(this);
    mKeyboard.removeChangeListener(this);
}

void PianoRoll::resized()
{
    mPlayhead.setSize(getWidth(), getHeight());
}

void PianoRoll::setZoomLevel(double inZoomLevel)
{
    mZoomLevel = inZoomLevel;
    mPlayhead.setZoomLevel(inZoomLevel);
    _refreshHover();
    repaint();
}

void PianoRoll::notesChanged()
{
    mLongestNoteSeconds = 0.0;

    for (const NoteEvent& note: mProcessor->getTranscriptionManager()->getNoteEventVector()) {
        mLongestNoteSeconds = std::max(mLongestNoteSeconds, getDrawnEndTime(note) - note.startTime);
    }

    _refreshHover();
    repaint();
}

void PianoRoll::updateEnablements()
{
    // With audio loaded and nothing transcribed, the roll is empty and the transcribe button sits
    // in the middle of it. A playhead sweeping across that button is noise over the one thing
    // there is to do here, so it is held back until there is a transcription to follow.
    const State state = mProcessor->getState();

    mPlayhead.setVisible(mProcessor->hasTranscription() || state == Recording);
    notesChanged();
}

void PianoRoll::paint(Graphics& g)
{
    g.fillAll(nn::colours::bgRoot);

    if (mProcessor->isRestoringTranscription()) {
        g.setColour(nn::colours::textScale);
        nn::drawTrackedText(g,
                            "RESTORING TRANSCRIPTION",
                            nn::fonts::meta(),
                            getLocalBounds().toFloat(),
                            juce::Justification::centred,
                            0.06f);
        return;
    }

    if (!mProcessor->canPlay()) {
        return;
    }

    _drawLanes(g);
    _drawNotes(g);

    const auto playhead_x = mPlayhead.isVisible() ? static_cast<int>(std::round(mPlayhead.getPlayheadX())) : 0;

    if (playhead_x > 0) {
        g.setColour(nn::colours::accentWashRoll());
        g.fillRect(0, 0, playhead_x, getHeight());
    }

    _drawTranscriptionFrontier(g);
}

void PianoRoll::_drawLanes(Graphics& g) const
{
    const Rectangle<float> local_bounds = getLocalBounds().toFloat();
    const auto width = static_cast<float>(getWidth());

    // Held back until there are notes to sit on them, so an empty roll does not read as a grid the
    // transcription failed to fill.
    const float alpha = mProcessor->getInstrumentMixer()->getTotalNoteCount() > 0 ? 1.0f : EMPTY_LANE_ALPHA;

    for (int note = mKeyboard.getRangeStart(); note <= mKeyboard.getRangeEnd(); note++) {
        if (!mKeyboard.getRectangleForKey(note).intersects(local_bounds)) {
            continue;
        }

        const auto [lane_y, lane_height] = _getNoteHeightAndWidthPianoRoll(note);

        g.setColour((_isWhiteKey(note) ? nn::colours::laneWhite : nn::colours::laneBlack).withMultipliedAlpha(alpha));
        g.fillRect(0.0f, lane_y, width, lane_height);

        // An octave separator on each C, which is the only thing standing in for the vertical grid
        // the design deliberately does without.
        if (note % 12 == 0) {
            g.setColour(nn::colours::divOctave.withMultipliedAlpha(alpha));
            g.fillRect(0.0f, lane_y + lane_height - 1.0f, width, 1.0f);
        }
    }
}

void PianoRoll::_drawNotes(Graphics& g) const
{
    const InstrumentMixer* mixer = mProcessor->getInstrumentMixer();

    for (const NoteEvent& note_event: mProcessor->getTranscriptionManager()->getNoteEventVector()) {
        const auto bounds = _getNoteBounds(note_event);

        if (!bounds.has_value()) {
            continue;
        }

        const juce::Colour colour = shadeByVelocity(mixer->colourForProgram(note_event.program), note_event.amplitude);
        const float alpha = mixer->isAudible(note_event.program) ? 1.0f : MUTED_NOTE_ALPHA;

        g.setColour(colour.withAlpha(alpha));
        g.fillRoundedRectangle(*bounds, NOTE_CORNER);

        // A note-on marker. Without it a run of repeated notes at one pitch reads as one long one.
        if (bounds->getWidth() > 2.0f * ONSET_EDGE_WIDTH) {
            g.setColour(nn::colours::noteOnsetEdge().withMultipliedAlpha(alpha));
            g.fillRect(bounds->withWidth(ONSET_EDGE_WIDTH));
        }
    }

    if (mHoveredNote.has_value()) {
        g.setColour(nn::colours::textBright);
        g.drawRoundedRectangle(
            mHoveredNote->bounds.expanded(HOVER_OUTLINE_WIDTH / 2.0f), NOTE_CORNER, HOVER_OUTLINE_WIDTH);
    }
}

std::optional<Rectangle<float>> PianoRoll::_getNoteBounds(const NoteEvent& inNote) const
{
    // The range always covers the whole transcription, so this only skips a note in the window
    // between it arriving and the keyboard being told about it -- and the keyboard asserts on
    // a key it has no position for.
    if (inNote.pitch < mKeyboard.getRangeStart() || inNote.pitch > mKeyboard.getRangeEnd()) {
        return std::nullopt;
    }

    const auto [note_y, note_height] = _getNoteHeightAndWidthPianoRoll(inNote.pitch);

    if (note_y < 0 || note_height >= static_cast<float>(getHeight())) {
        return std::nullopt;
    }

    const float x = _timeToPixel(static_cast<float>(inNote.startTime));
    const float width = std::max(1.0f, _timeToPixel(static_cast<float>(getDrawnEndTime(inNote))) - x - 1.0f);

    return Rectangle<float>(x, note_y, width, note_height);
}

std::span<const NoteEvent> PianoRoll::_getNotesNear(double inTime) const
{
    // Sorted by start time.
    const auto& notes = mProcessor->getTranscriptionManager()->getNoteEventVector();

    // One more pixel, as that is the least a note is drawn with.
    const double earliest_start = inTime - mLongestNoteSeconds - static_cast<double>(_pixelToTime(1.0f));

    const auto first = std::ranges::lower_bound(notes, earliest_start, {}, &NoteEvent::startTime);
    const auto end = std::ranges::upper_bound(first, notes.end(), inTime, {}, &NoteEvent::startTime);

    return {first, end};
}

std::optional<PianoRoll::HoveredNote> PianoRoll::_findNoteAt(Point<float> inPosition) const
{
    if (!mProcessor->canPlay()) {
        return std::nullopt;
    }

    const InstrumentMixer* mixer = mProcessor->getInstrumentMixer();
    const auto notes = _getNotesNear(static_cast<double>(_pixelToTime(inPosition.x)));
    std::optional<HoveredNote> muted_note;

    // Backwards, as the last note drawn is the one on top.
    for (auto it = notes.rbegin(); it != notes.rend(); ++it) {
        const auto bounds = _getNoteBounds(*it);

        if (!bounds.has_value() || !bounds->contains(inPosition)) {
            continue;
        }

        if (mixer->isAudible(it->program)) {
            return HoveredNote {*it, *bounds};
        }

        // Muted notes are nearly transparent: the one that reads as being there is the audible one
        // behind them, if any.
        if (!muted_note.has_value()) {
            muted_note = HoveredNote {*it, *bounds};
        }
    }

    return muted_note;
}

void PianoRoll::_updateHover(std::optional<Point<float>> inPosition)
{
    const auto hovered = inPosition.has_value() ? _findNoteAt(*inPosition) : std::nullopt;

    const auto old_outline = mHoveredNote.has_value() ? mHoveredNote->bounds : Rectangle<float>();
    const auto new_outline = hovered.has_value() ? hovered->bounds : Rectangle<float>();

    if (old_outline != new_outline) {
        for (const auto& outline: {old_outline, new_outline}) {
            if (!outline.isEmpty()) {
                repaint(outline.expanded(HOVER_OUTLINE_WIDTH + 1.0f).getSmallestIntegerContainer());
            }
        }
    }

    mHoveredNote = hovered;

    if (mHoveredNote.has_value()) {
        mNoteLabel.setNote(mHoveredNote->note);
        _placeNoteLabel(*mHoveredNote, *inPosition);
    }

    mNoteLabel.setVisible(mHoveredNote.has_value());
}

void PianoRoll::_refreshHover()
{
    _updateHover(isMouseOver() ? std::optional(getMouseXYRelative().toFloat()) : std::nullopt);
}

void PianoRoll::_placeNoteLabel(const HoveredNote& inHovered, Point<float> inMousePosition)
{
    // This component is as wide as the whole timeline, and only the viewport's part of it is on screen.
    auto visible_area = getLocalBounds();

    if (const auto* viewport = findParentComponentOfClass<Viewport>()) {
        visible_area = visible_area.getIntersection(
            getLocalArea(viewport, Rectangle<int>(viewport->getViewWidth(), viewport->getViewHeight())));
    }

    const auto note_area = inHovered.bounds.getSmallestIntegerContainer();
    const int y_above = note_area.getY() - NOTE_LABEL_GAP - mNoteLabel.getHeight();
    const int y = y_above >= visible_area.getY() ? y_above : note_area.getBottom() + NOTE_LABEL_GAP;

    // Next to the mouse rather than the note's start, which can be scrolled out of view.
    mNoteLabel.setBounds(
        mNoteLabel.getBounds().withPosition(roundToInt(inMousePosition.x), y).constrainedWithin(visible_area));
}

void PianoRoll::_startAudition(const NoteEvent& inNote)
{
    mProcessor->getPlayer()->startAudition(inNote);
    mAuditionedNote = inNote;
    _updateLitKeys();
}

void PianoRoll::_stopAudition()
{
    if (!mAuditionedNote.has_value()) {
        return;
    }

    mProcessor->getPlayer()->stopAudition();
    mAuditionedNote.reset();
    _updateLitKeys();
}

void PianoRoll::_updateLitKeys()
{
    // Pitch, then program. Sorted, so that a key's colours keep their order from one frame to the next.
    std::set<std::pair<int, int>> active_notes;

    if (mAuditionedNote.has_value()) {
        active_notes.emplace(mAuditionedNote->pitch, mAuditionedNote->program);
    }

    if (mProcessor->getPlayer()->isPlaying()) {
        const double time = mProcessor->getPlayer()->getPlayheadPositionSeconds();

        for (const NoteEvent& note: _getNotesNear(time)) {
            if (time < getDrawnEndTime(note) && mProcessor->getInstrumentMixer()->isAudible(note.program)) {
                active_notes.emplace(note.pitch, note.program);
            }
        }
    }

    const bool is_per_instrument = NnGlobalSettings::getKeysLitPerInstrument();
    Keyboard::LitKeys lit_keys;

    for (const auto& [pitch, program]: active_notes) {
        auto& colours = lit_keys[static_cast<std::size_t>(pitch)];

        if (is_per_instrument || colours.empty()) {
            colours.push_back(_getLitKeyColour(program));
        }
    }

    mKeyboard.setLitKeys(lit_keys);
}

Colour PianoRoll::_getLitKeyColour(int inProgram) const
{
    if (!NnGlobalSettings::getKeysLitPerInstrument()) {
        return nn::colours::accent;
    }

    return inProgram == InstrumentSynth::KEYBOARD_PROGRAM
               ? instrumentColourForGroup(msl::InstrumentGroup::AcousticPiano)
               : mProcessor->getInstrumentMixer()->colourForProgram(inProgram);
}

void PianoRoll::_drawTranscriptionFrontier(Graphics& g) const
{
    if (!mProcessor->isTranscriptionUnfinished()) {
        return;
    }

    // Past this line nothing has been decoded yet, so the piano roll is empty and the synth is
    // silent. Shading it says which, rather than leaving the two indistinguishable from a
    // transcription that simply found nothing there.
    const auto finalized_through = mProcessor->getTranscriptionManager()->getFinalizedThrough();
    const float frontier_x = _timeToPixel(static_cast<float>(finalized_through));
    const auto width = static_cast<float>(getWidth());

    if (frontier_x >= width) {
        return;
    }

    g.setColour(nn::colours::untranscribedShade());
    g.fillRect(frontier_x, 0.0f, width - frontier_x, static_cast<float>(getHeight()));

    g.setColour(nn::colours::divStrong);
    g.drawVerticalLine(static_cast<int>(std::round(frontier_x)), 0.0f, static_cast<float>(getHeight()));
}

void PianoRoll::changeListenerCallback(ChangeBroadcaster* source)
{
    // Both change what is drawn here: the keyboard scrolling moves every lane, and the mixer can
    // change a note's colour or dim a whole instrument.
    if (source == &mKeyboard || source == mProcessor->getInstrumentMixer()) {
        _refreshHover();
        repaint();
    }
}

void PianoRoll::mouseDown(const MouseEvent& event)
{
    _stopAudition();
    _updateHover(event.position);

    if (mHoveredNote.has_value()) {
        _startAudition(mHoveredNote->note);
    } else {
        mPlayhead.setPlayheadTime(_pixelToTime(static_cast<float>(event.x)));
    }
}

void PianoRoll::mouseUp(const MouseEvent& event)
{
    _stopAudition();

    // The mouse may have been dragged somewhere else since mouseDown.
    _updateHover(getLocalBounds().toFloat().contains(event.position) ? std::optional(event.position) : std::nullopt);
}

void PianoRoll::mouseMove(const MouseEvent& event)
{
    _updateHover(event.position);
}

void PianoRoll::mouseExit(const MouseEvent& event)
{
    ignoreUnused(event);
    _updateHover(std::nullopt);
}

void PianoRoll::_onVBlankCallback()
{
    _updateLitKeys();

    if (!mPlayhead.isVisible()) {
        return;
    }

    const auto playhead_x = static_cast<int>(std::round(mPlayhead.getPlayheadX()));

    if (playhead_x == mLastPlayheadX) {
        return;
    }

    const int from = std::min(playhead_x, mLastPlayheadX);
    const int to = std::max(playhead_x, mLastPlayheadX);
    mLastPlayheadX = playhead_x;

    repaint(from - 2, 0, to - from + 4, getHeight());
}

float PianoRoll::_timeToPixel(float inTime) const
{
    return inTime * static_cast<float>(mBaseNumPixelsPerSecond * mZoomLevel);
}

float PianoRoll::_pixelToTime(float inPixel) const
{
    return inPixel / static_cast<float>(mBaseNumPixelsPerSecond * mZoomLevel);
}

std::pair<float, float> PianoRoll::_getNoteHeightAndWidthPianoRoll(int inNote) const
{
    const int range_start = mKeyboard.getRangeStart();
    const int range_end = mKeyboard.getRangeEnd();

    jassert(inNote >= range_start && inNote <= range_end);

    // The lanes at the two ends have no neighbour on one side, so they take the space between
    // themselves and the one neighbour they do have.
    if (inNote == range_start) {
        return {
            _noteBottomY(inNote + 1),
            _noteBottomY(inNote) - _noteBottomY(inNote + 1),
        };
    } else if (inNote == range_end) {
        return {_noteTopY(inNote), _noteTopY(inNote - 1) - _noteTopY(inNote)};
    } else {
        if (_isWhiteKey(inNote)) {
            return {_noteBottomY(inNote + 1), _noteTopY(inNote - 1) - _noteBottomY(inNote + 1)};
        } else {
            return {_noteTopY(inNote), mKeyboard.getBlackNoteWidth()};
        }
    }
}

float PianoRoll::_noteTopY(int inNote) const
{
    return _noteBottomY(inNote) - _getNoteWidth(inNote);
}

float PianoRoll::_noteBottomY(int inNote) const
{
    // Measured off the keyboard rather than off this component: the key positions it returns are
    // relative to its own extent, and the two only line up because they are laid out to the same
    // height. Reading it from the source removes the "only because" from that sentence.
    return static_cast<float>(mKeyboard.getHeight()) - mKeyboard.getKeyStartPosition(inNote);
}

bool PianoRoll::_isWhiteKey(int inNote)
{
    int note = inNote % 12;
    return (note == 0 || note == 2 || note == 4 || note == 5 || note == 7 || note == 9 || note == 11);
}

float PianoRoll::_getNoteWidth(int inNote) const
{
    return _isWhiteKey(inNote) ? mKeyboard.getKeyWidth() : mKeyboard.getBlackNoteWidth();
}
