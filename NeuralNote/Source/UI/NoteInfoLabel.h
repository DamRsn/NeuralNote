//
// The label naming the note under the mouse in the piano roll.
//

#ifndef NoteInfoLabel_h
#define NoteInfoLabel_h

#include "InstrumentInfo.h"
#include "NnFonts.h"
#include "NnLook.h"
#include "NoteEvent.h"

/** Says which note this is: its instrument, pitch, velocity and length. Ignores the mouse. */
class NoteInfoLabel : public juce::Component
{
public:
    NoteInfoLabel()
    {
        setInterceptsMouseClicks(false, false);

        // Only there under a mouse, and would come and go as an unnamed element otherwise.
        setAccessible(false);
    }

    /** Resizes to fit inNote's description. The position is the caller's. */
    void setNote(const NoteEvent& inNote)
    {
        const juce::String text = _describe(inNote);

        if (text == mText) {
            return;
        }

        mText = text;

        const float text_width = juce::GlyphArrangement::getStringWidth(nn::fonts::statusBar(), mText);
        setSize(juce::roundToInt(std::ceil(text_width)) + 2 * PAD_X, HEIGHT);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        nn::drawPopupSurface(g, getLocalBounds().toFloat());

        g.setColour(nn::colours::textPrimary);
        g.setFont(nn::fonts::statusBar());
        g.drawText(mText, getLocalBounds(), juce::Justification::centred, false);
    }

private:
    static juce::String _describe(const NoteEvent& inNote)
    {
        // Null outside the range General MIDI names.
        const char* const drum_name =
            inNote.isDrum() ? juce::MidiMessage::getRhythmInstrumentName(inNote.pitch) : nullptr;

        juce::StringArray parts;
        parts.add(instrumentDisplayFor(inNote.program).name);
        parts.add(drum_name != nullptr ? juce::String(drum_name)
                                       : juce::MidiMessage::getMidiNoteName(inNote.pitch, true, true, MIDDLE_C_OCTAVE));

        // Rounded as it is for the MIDI output and files.
        parts.add("velocity "
                  + juce::String(juce::MidiMessage::floatValueToMidiByte(static_cast<float>(inNote.amplitude))));

        // The length of a drum hit is nominal, not measured.
        if (!inNote.isDrum()) {
            parts.add(juce::String(inNote.endTime - inNote.startTime, 2) + " s");
        }

        return parts.joinIntoString(" " + nn::separatorDot() + " ");
    }

    static constexpr int PAD_X = 8;
    static constexpr int HEIGHT = 22;

    // The octave the keyboard's own C labels give MIDI note 60.
    static constexpr int MIDDLE_C_OCTAVE = 4;

    juce::String mText;
};

#endif // NoteInfoLabel_h
