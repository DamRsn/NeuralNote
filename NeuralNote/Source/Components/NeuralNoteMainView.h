//
// Created by Damien Ronssin on 06.03.23.
//

#ifndef PluginMainView_h
#define PluginMainView_h

#include <JuceHeader.h>

#include "ActivityAnnouncer.h"
#include "InstrumentMenu.h"
#include "NnAccessibility.h"
#include "NnId.h"
#include "PluginProcessor.h"
#include "Sidebar.h"
#include "TopBar.h"
#include "UpdateCheck.h"
#include "VisualizationPanel.h"

class NeuralNoteMainView
    : public nn::accessibility::Group<Component>
    , public ValueTree::Listener
    , private juce::ChangeListener
{
public:
    explicit NeuralNoteMainView(NeuralNoteAudioProcessor& processor);

    ~NeuralNoteMainView() override;

    void resized() override;

    void paint(Graphics& g) override;

    void repaintPianoRoll();

    /**
     * Resets the view to its empty state. Called by the processor from every path that clears,
     * so it must stay idempotent.
     */
    void clear();

    bool keyPressed(const KeyPress& key) override;

    /** Also hears the clicks on everything in the view, to settle where they put the keyboard focus. */
    void mouseDown(const MouseEvent& e) override;

private:
    void updateEnablements();

    /** The processor's state has changed, or the transcription has progressed. */
    void changeListenerCallback(juce::ChangeBroadcaster* inSource) override;

    void valueTreePropertyChanged(ValueTree& treeWhosePropertyHasChanged, const Identifier& property) override;

    /** Rebuilt each time the menu opens: the compute devices are listed after the editor opens. */
    void _buildSettingsMenu();

    /** Re-evaluates every tick and enablement predicate. */
    void _refreshSettingsMenu();

    void _updateTooltipVisibility();

    /** Shows or hides the instrument picker, and lights the "+" to match. */
    void _setInstrumentMenuOpen(bool inIsOpen);

    /** Moves the playhead, stopping at either end of the audio. */
    void _seekBy(double inSeconds);

    NeuralNoteAudioProcessor& mProcessor;

    TopBar mTopBar;
    Sidebar mSidebar;
    VisualizationPanel mVisualizationPanel;

    std::unique_ptr<TooltipWindow> mTooltipWindow;

    // A child of the main view rather than of the sidebar: its scrim covers the whole editor, and
    // its shadow falls outside the sidebar's bounds.
    InstrumentMenu mInstrumentMenu;

    std::unique_ptr<PopupMenu> mSettingsMenu;

    std::vector<std::pair<int, std::function<bool()>>> mSettingsMenuItemsShouldBeTicked;

    // Items absent from this one stay enabled.
    std::vector<std::pair<int, std::function<bool()>>> mSettingsMenuItemsShouldBeEnabled;

    std::unique_ptr<UpdateCheck> mUpdateCheck;

    ActivityAnnouncer mActivityAnnouncer;
};

#endif // PluginMainView_h
