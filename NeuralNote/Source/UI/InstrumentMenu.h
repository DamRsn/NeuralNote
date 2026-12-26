//
// Created by Damien Ronssin on 12.08.26.
//

#ifndef InstrumentMenu_h
#define InstrumentMenu_h

#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "NnListRow.h"
#include "NnPanel.h"
#include "muscriptor/note.hpp"

class NeuralNoteAudioProcessor;

/**
 * The picker behind the sidebar's "+": every instrument the model can name, ticked where it is
 * selected, with "Automatic" at the top for the default of letting the model choose.
 *
 * A component rather than a juce::PopupMenu: the selection is a multi-select, so the panel has to
 * stay open across clicks.
 *
 * It covers the whole editor: everything outside the panel is the scrim that closes it.
 */
class InstrumentMenu : public NnPanel
{
public:
    explicit InstrumentMenu(NeuralNoteAudioProcessor& inProcessor);

    /** Puts the panel's top-right corner here, in this component's coordinates. */
    void setPanelAnchor(juce::Point<int> inTopRight);

    /** Fired when the menu closes itself: a click on the scrim, or Escape. */
    std::function<void()> onDismiss;

    void resized() override;

    void paint(juce::Graphics& g) override;

    void mouseDown(const juce::MouseEvent& inEvent) override;

    bool keyPressed(const juce::KeyPress& inKey) override;

    void visibilityChanged() override;

private:
    /** One offer in the list. No group means "Automatic", which is the empty selection. */
    class Row : public NnListRow
    {
    public:
        Row(const juce::String& inName, std::optional<msl::InstrumentGroup> inGroup);

        void paintButton(juce::Graphics& g, bool inIsHighlighted, bool inIsDown) override;

        const std::optional<msl::InstrumentGroup> group;
    };

    /** The first ticked row. */
    juce::Component* getInitialFocus() override;

    void _addRow(const juce::String& inName, std::optional<msl::InstrumentGroup> inGroup);

    /** Brings the ticks in line with the stored selection. */
    void _updateTicks();

    int _listHeight() const;

    juce::Rectangle<int> _panelBounds() const;

    NeuralNoteAudioProcessor& mProcessor;

    std::vector<std::unique_ptr<Row>> mRows;

    // Holds the rows, at their full height, for the viewport to scroll.
    juce::Component mRowList;
    juce::Viewport mViewport;

    juce::Point<int> mAnchor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentMenu)
};

#endif // InstrumentMenu_h
