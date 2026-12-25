//
// Created by Damien Ronssin on 06.03.23.
//

#include "NeuralNoteMainView.h"

#include "ComputeDevices.h"
#include "CrashReporter.h"
#include "MidiFileWriter.h"
#include "NeuralNoteTooltips.h"
#include "NNFileUtils.h"
#include "NnAccessibility.h"
#include "NnFonts.h"
#include "NnGlobalSettings.h"
#include "NnLogger.h"
#include "NnLook.h"
#include "PluginEditor.h"
#include "TimeDisplay.h"

namespace
{
/** Between the update notification and the status bar below it. */
constexpr int UPDATE_NOTIFICATION_GAP = 10;
} // namespace

NeuralNoteMainView::NeuralNoteMainView(NeuralNoteAudioProcessor& processor)
    : mProcessor(processor)
    , mTopBar(processor)
    , mSidebar(processor)
    , mVisualizationPanel(&processor)
    , mInstrumentMenu(processor)
{
    mProcessor.addListenerToStateValueTree(this);
    jassert(mProcessor.getValueTree().hasProperty(NnId::PlayheadCenteredId));

    addAndMakeVisible(mTopBar);
    addAndMakeVisible(mSidebar);
    addAndMakeVisible(mVisualizationPanel);

    addChildComponent(mInstrumentMenu);
    mInstrumentMenu.onDismiss = [this] { _setInstrumentMenuOpen(false); };

    // Only ever opens: while the menu is up its scrim covers the "+" as well, so a second click
    // there is the click that closes it.
    mSidebar.onAddInstrument = [this] { _setInstrumentMenuOpen(true); };

    mUpdateCheck = std::make_unique<UpdateCheck>();

    // Off this thread: the first listing initialises the GPU backends.
    ComputeDevices::prepare();

    // Whether instruments can be picked depends on the model.
    mVisualizationPanel.onModelInUseChanged = [this] { updateEnablements(); };

    mTopBar.getModelButton().onClick = [this] {
        mVisualizationPanel.setModelPanelOpen(!mVisualizationPanel.isModelPanelVisible());
        mTopBar.syncModelButton(mVisualizationPanel.isModelPanelVisible());
    };

    // Closed from inside the panel: the focus was in it, and goes back to the button that opened it.
    mVisualizationPanel.onModelPanelClosed = [this] {
        mTopBar.syncModelButton(mVisualizationPanel.isModelPanelVisible());
        mTopBar.getModelButton().grabKeyboardFocus();
    };

    mTopBar.getSettingsButton().onClick = [this] {
        _buildSettingsMenu();
        mSettingsMenu->showMenuAsync(PopupMenu::Options().withTargetComponent(&mTopBar.getSettingsButton()));
    };

    mTopBar.getFollowButton().getToggleStateValue().referTo(
        mProcessor.getValueTree().getPropertyAsValue(NnId::PlayheadCenteredId, nullptr));
    NeuralNoteMainView::valueTreePropertyChanged(mProcessor.getValueTree(), NnId::PlayheadCenteredId);

    mTopBar.getLoopButton().getToggleStateValue().referTo(
        mProcessor.getValueTree().getPropertyAsValue(NnId::LoopEnabledId, nullptr));

    mTopBar.getBackButton().onClick = [this] {
        mProcessor.getPlayer()->returnToStart();
        mTopBar.syncTransportToggles();
        mVisualizationPanel.getAudioMidiViewport().setViewPositionProportionately(0, 0);
    };

    _updateTooltipVisibility();

    setWantsKeyboardFocus(true);
    setTitle("NeuralNote");

    updateEnablements();

    addChildComponent(mUpdateCheck.get());
    mUpdateCheck->checkForUpdate(false);

    // Only to notice the processor state and the transport changing under the UI. Nothing here
    // repaints unconditionally: everything that moves per frame is on a vblank callback of its own.
    startTimerHz(20);
}

NeuralNoteMainView::~NeuralNoteMainView()
{
    mProcessor.removeListenerFromStateValueTree(this);
}

void NeuralNoteMainView::resized()
{
    auto bounds = getLocalBounds();

    mTopBar.setBounds(bounds.removeFromTop(nn::metrics::topBarHeight));
    mSidebar.setBounds(bounds.removeFromLeft(nn::metrics::sidebarWidth));
    mVisualizationPanel.setBounds(bounds);

    // Just above the status bar. Wider than the panel needs -- it sizes itself to its message and
    // pins itself to the right of this, so what is set here is the room it has to grow into.
    mUpdateCheck->setBounds(bounds.getRight() - 460,
                            bounds.getBottom() - nn::metrics::statusBarHeight - UPDATE_NOTIFICATION_GAP
                                - nn::metrics::menuRowHeight,
                            460 - nn::metrics::menuPadX,
                            nn::metrics::menuRowHeight);

    mInstrumentMenu.setBounds(getLocalBounds());
    mInstrumentMenu.setPanelAnchor(mSidebar.getPosition() + mSidebar.getMenuAnchor());
}

void NeuralNoteMainView::_setInstrumentMenuOpen(bool inIsOpen)
{
    mInstrumentMenu.setVisible(inIsOpen);
    mSidebar.setMenuOpen(inIsOpen);

    if (inIsOpen) {
        // Above the update notification, which is added after it and would otherwise sit on top.
        mInstrumentMenu.toFront(false);
    }

    if (!inIsOpen) {
        // The menu took the focus to hear Escape. It goes back to the "+" that opened the menu, so
        // a keyboard or screen reader user is where they were; the transport shortcuts still reach
        // this from there. Here when the "+" has gone.
        if (!mSidebar.focusAddButton()) {
            grabKeyboardFocus();
        }
    }
}

void NeuralNoteMainView::paint(Graphics& g)
{
    g.fillAll(nn::colours::bgRoot);
}

void NeuralNoteMainView::timerCallback()
{
    mTopBar.syncTransportToggles();

    // The model panel changes what the button shows -- its cross, its selection -- without telling it.
    mTopBar.syncModelButton(mVisualizationPanel.isModelPanelVisible());

    const State processor_state = mProcessor.getState();

    // The progress is spoken as it goes, pausing and resuming included; the end is spoken here,
    // with what it produced. A paused run is not over, so it does not count as an end.
    const bool is_transcribing = processor_state == Processing || processor_state == Paused;

    if (mWasTranscribing && !is_transcribing) {
        if (processor_state == PopulatedAudioAndMidiRegions) {
            const int num_notes = mProcessor.getInstrumentMixer()->getTotalNoteCount();
            nn::a11y::announce(*this,
                               "Transcription finished, " + juce::String(num_notes)
                                   + (num_notes == 1 ? " note" : " notes"));
        } else {
            nn::a11y::announce(*this, "Transcription stopped");
        }
    }

    mWasTranscribing = is_transcribing;

    if (mPrevState != processor_state) {
        mPrevState = processor_state;
        updateEnablements();
    }
}

void NeuralNoteMainView::repaintPianoRoll()
{
    mVisualizationPanel.repaintPianoRoll();
}

void NeuralNoteMainView::clear()
{
    jassert(MessageManager::getInstance()->isThisTheMessageThread());

    mVisualizationPanel.clear();
    updateEnablements();
}

bool NeuralNoteMainView::keyPressed(const KeyPress& key)
{
    if (key == KeyPress(KeyPress::spaceKey, ModifierKeys::shiftModifier, 0)) {
        mTopBar.getBackButton().triggerClick();
        return true;
    }

    if (key == KeyPress::spaceKey) {
        mTopBar.getPlayPauseButton().triggerClick();
        return true;
    }

    if (key == KeyPress(KeyPress::backspaceKey, ModifierKeys::shiftModifier, 0)) {
        auto& clear_button = mVisualizationPanel.getToolbar().getClearButton();

        if (clear_button.isEnabled()) {
            clear_button.triggerClick();
        } else {
            nn::a11y::announce(*this, "Nothing to clear");
        }

        return true;
    }

    // Clicking the waveform is the only other way to move the playhead. Ctrl keeps plain arrows
    // for the faders, which pass Ctrl+arrows on to here.
    if (key.getModifiers().isCtrlDown() && !key.getModifiers().isAltDown()
        && (key.isKeyCode(KeyPress::leftKey) || key.isKeyCode(KeyPress::rightKey))) {
        const double step = key.getModifiers().isShiftDown() ? 5.0 : 1.0;
        _seekBy(key.isKeyCode(KeyPress::leftKey) ? -step : step);
        return true;
    }

    if (key == KeyPress('r', juce::ModifierKeys::noModifiers, 0)) {
        _pressShortcut(mTopBar.getRecordButton(), "Record", "Clear the audio to record");
        return true;
    }

    if (key == KeyPress('m', juce::ModifierKeys::noModifiers, 0)) {
        _pressShortcut(mTopBar.getMuteButton(), "Mute input", "Mute input is not available now");
        return true;
    }

    if (key == KeyPress('c', juce::ModifierKeys::noModifiers, 0)) {
        _pressShortcut(mTopBar.getFollowButton(), "Follow playhead", "No audio to play");
        return true;
    }

    if (key == KeyPress('l', juce::ModifierKeys::noModifiers, 0)) {
        _pressShortcut(mTopBar.getLoopButton(), "Loop", "No audio to play");
        return true;
    }

    // Controls that use the arrows have taken them by now. Left to go on, they would reach the
    // host and move the focus out of the plugin.
    if (key == KeyPress::leftKey || key == KeyPress::rightKey || key == KeyPress::upKey || key == KeyPress::downKey) {
        return true;
    }

    return false;
}

std::unique_ptr<AccessibilityHandler> NeuralNoteMainView::createAccessibilityHandler()
{
    return std::make_unique<AccessibilityHandler>(*this, AccessibilityRole::group);
}

void NeuralNoteMainView::_pressShortcut(NnFlatButton& inButton, const String& inName, const String& inWhyUnavailable)
{
    if (!inButton.isEnabled()) {
        nn::a11y::announce(*this, inWhyUnavailable);
        return;
    }

    // The click arrives a moment later, so the new state is worked out here. With the focus on the
    // button NVDA reports the change itself.
    const bool will_be_on = !inButton.getToggleState();
    inButton.triggerClick();

    if (!inButton.hasKeyboardFocus(false)) {
        nn::a11y::announce(*this, inName + (will_be_on ? " on" : " off"));
    }
}

void NeuralNoteMainView::_seekBy(double inSeconds)
{
    if (!mProcessor.canPlay()) {
        nn::a11y::announce(*this, "No audio to play");
        return;
    }

    Player* player = mProcessor.getPlayer();
    const double duration = mProcessor.getSourceAudioManager()->getAudioSampleDuration();
    const double current = player->getPlayheadPositionSeconds();

    // The player refuses the very end of the audio, so the last stop is a hundredth before it.
    const double target = std::clamp(current + inSeconds, 0.0, std::max(0.0, duration - 0.01));

    // Already at that end: nothing moved, so nothing is said.
    if (std::abs(target - current) < 0.005) {
        return;
    }

    player->setPlayheadPositionSeconds(target);
    nn::a11y::announce(*this, TimeDisplay::formatTime(target));
}

void NeuralNoteMainView::updateEnablements()
{
    mPrevState = mProcessor.getState();

    mTopBar.updateEnablements();
    mTopBar.syncTransportToggles();
    mSidebar.updateEnablements();
    mVisualizationPanel.updateEnablements();

    // The selection is fixed once a transcription exists, and the "+" goes away with it, as it does
    // for a model that takes none. A menu left open over that would be offering a choice that no
    // longer applies.
    if (!mSidebar.canPickInstruments() && mInstrumentMenu.isVisible()) {
        _setInstrumentMenuOpen(false);
    }
}

void NeuralNoteMainView::valueTreePropertyChanged(ValueTree& treeWhosePropertyHasChanged, const Identifier& property)
{
    if (property == NnId::PlayheadCenteredId) {
        const bool should_center = treeWhosePropertyHasChanged.getProperty(property);
        mTopBar.getFollowButton().setToggleState(should_center, sendNotification);
        mVisualizationPanel.getCombinedAudioMidiRegion().setCenterView(should_center);
    }

    if (property == NnId::SelectedInstrumentGroupsId) {
        // The transcribe button names how many instruments it is about to look for.
        mVisualizationPanel.updateEnablements();
    }
}

void NeuralNoteMainView::_buildSettingsMenu()
{
    mSettingsMenu = std::make_unique<PopupMenu>();
    mSettingsMenuItemsShouldBeTicked.clear();
    mSettingsMenuItemsShouldBeEnabled.clear();

    int item_id = 0;

    // Applies from the next transcription: the model is loaded per run.
    PopupMenu device_menu;
    String device_menu_name = "Compute device";

    if (const std::vector<ggs::Device>* devices = ComputeDevices::tryGet()) {
        // Against the model a transcription would load. Only devices an earlier load tried are marked.
        std::optional<ComputeDevices::Support> support;

        if (const auto model_size = NNFileUtils::getInstalledModelSize(NnGlobalSettings::getModelSize())) {
            support = ComputeDevices::knownSupport(*model_size);
        }

        const auto is_supported = [&support](std::size_t inIndex) {
            return !support.has_value() || !(*support)[inIndex].has_value() || (*support)[inIndex]->supported();
        };

        const auto is_selected = [devices](std::optional<std::size_t> inIndex) {
            return ComputeDevices::resolve(*devices, NnGlobalSettings::getComputeDevice()) == inIndex;
        };

        const auto add_device_item = [&](const String& inLabel,
                                         std::optional<std::size_t> inIndex,
                                         const ComputeDeviceChoice& inChoice,
                                         bool inEnabled) {
            auto device_item = PopupMenu::Item(inLabel);
            device_item.setID(++item_id);
            device_item.setEnabled(inEnabled);
            mSettingsMenuItemsShouldBeEnabled.emplace_back(device_item.itemID, [inEnabled] { return inEnabled; });
            mSettingsMenuItemsShouldBeTicked.emplace_back(device_item.itemID,
                                                          [is_selected, inIndex] { return is_selected(inIndex); });
            device_item.setTicked(mSettingsMenuItemsShouldBeTicked.back().second());
            device_item.setAction([this, inChoice] {
                NnGlobalSettings::setComputeDevice(inChoice);
                _refreshSettingsMenu();
            });
            device_menu.addItem(device_item);
        };

        const String auto_label =
            "Auto (" + String(ComputeDevices::label(*devices, ComputeDevices::autoIndex(*devices, support))) + ")";
        const auto selected = ComputeDevices::resolve(*devices, NnGlobalSettings::getComputeDevice());
        device_menu_name +=
            ": " + (selected.has_value() ? String(ComputeDevices::label(*devices, *selected)) : auto_label);

        add_device_item(auto_label, std::nullopt, {}, true);
        device_menu.addSeparator();

        for (std::size_t i = 0; i < devices->size(); ++i) {
            const String device_label = ComputeDevices::label(*devices, i);

            const bool created = !support.has_value() || !(*support)[i].has_value() || (*support)[i]->created();

            add_device_item(is_supported(i) ? device_label
                            : created       ? device_label + " (not supported)"
                                            : device_label + " (unavailable)",
                            i,
                            ComputeDevices::choiceFor(*devices, i),
                            is_supported(i));
        }
    }

    else {
        auto detecting_item = PopupMenu::Item("Detecting devices...");
        detecting_item.setID(++item_id);
        detecting_item.setEnabled(false);
        mSettingsMenuItemsShouldBeEnabled.emplace_back(detecting_item.itemID, [] { return false; });
        device_menu.addItem(detecting_item);
    }

    mSettingsMenu->addSubMenu(device_menu_name, device_menu);
    mSettingsMenu->addSeparator();

    auto tooltip_visibility_item = PopupMenu::Item("Show tooltips");
    tooltip_visibility_item.setID(++item_id);
    tooltip_visibility_item.setEnabled(true);
    mSettingsMenuItemsShouldBeTicked.emplace_back(tooltip_visibility_item.itemID,
                                                  [] { return NnGlobalSettings::getTooltipsVisible(); });
    tooltip_visibility_item.setTicked(mSettingsMenuItemsShouldBeTicked.back().second());
    tooltip_visibility_item.setAction([this] {
        NnGlobalSettings::setTooltipsVisible(!NnGlobalSettings::getTooltipsVisible());
        _updateTooltipVisibility();
        _refreshSettingsMenu();
    });
    mSettingsMenu->addItem(tooltip_visibility_item);

    // The editor applies this factor, clamped to what the display can hold, and writes back the
    // one it used -- so a preset too large for the screen ends up unticked.
    PopupMenu scale_menu;

    for (const double scale: {0.5, 0.75, 1.0, 1.25, 1.5, 2.0}) {
        auto scale_item = PopupMenu::Item(String(roundToInt(scale * 100.0)) + "%");
        scale_item.setID(++item_id);
        scale_item.setEnabled(true);
        mSettingsMenuItemsShouldBeTicked.emplace_back(scale_item.itemID, [this, item_scale = scale] {
            auto* editor = findParentComponentOfClass<NeuralNoteEditor>();
            return editor != nullptr && std::abs(editor->getAppliedScale() - item_scale) < 0.005;
        });
        scale_item.setTicked(mSettingsMenuItemsShouldBeTicked.back().second());
        scale_item.setAction([this, item_scale = scale] {
            // applyScale stores what it settled on, by the same path a resize drag takes.
            if (auto* editor = findParentComponentOfClass<NeuralNoteEditor>()) {
                editor->applyScale(item_scale);
            }

            _refreshSettingsMenu();
        });
        scale_menu.addItem(scale_item);
    }

    mSettingsMenu->addSubMenu("Window size", scale_menu);

    auto reset_zoom_item = PopupMenu::Item("Reset piano roll zoom");
    reset_zoom_item.setID(++item_id);
    reset_zoom_item.setTicked(false);
    reset_zoom_item.setAction([this] {
        mProcessor.getValueTree().setProperty(NnId::ZoomLevelId, 1.0, nullptr);

        // Negative returns the vertical zoom to fitting itself to the transcription, which is what
        // it does before the slider is ever touched.
        mProcessor.getValueTree().setProperty(NnId::VerticalZoomId, -1.0, nullptr);
    });
    mSettingsMenu->addItem(reset_zoom_item);
    mSettingsMenu->addSeparator();

    // A dense mix can name more instruments than MIDI has channels; see MidiOverflowMode.
    PopupMenu overflow_menu;

    for (const auto& [mode, label]:
         {std::pair {MidiOverflowMode::ReuseChannels, "Reuse the last channels"},
          std::pair {MidiOverflowMode::DropExtraInstruments, "Drop the extra instruments"}}) {
        auto overflow_item = PopupMenu::Item(label);
        overflow_item.setID(++item_id);
        overflow_item.setEnabled(true);
        mSettingsMenuItemsShouldBeTicked.emplace_back(overflow_item.itemID, [this, item_mode = mode] {
            return static_cast<int>(mProcessor.getValueTree().getProperty(
                       NnId::MidiOverflowModeId, static_cast<int>(MidiOverflowMode::ReuseChannels)))
                   == static_cast<int>(item_mode);
        });
        overflow_item.setTicked(mSettingsMenuItemsShouldBeTicked.back().second());
        overflow_item.setAction([this, item_mode = mode] {
            mProcessor.getValueTree().setProperty(NnId::MidiOverflowModeId, static_cast<int>(item_mode), nullptr);
            _refreshSettingsMenu();
        });
        overflow_menu.addItem(overflow_item);
    }

    mSettingsMenu->addSubMenu("MIDI export on channel overflow", overflow_menu);

#if JUCE_WINDOWS
    mSettingsMenu->addSeparator();

    PopupMenu crash_menu;

    auto crash_reports_item = PopupMenu::Item("Enable crash reports");
    crash_reports_item.setID(++item_id);
    crash_reports_item.setEnabled(true);
    mSettingsMenuItemsShouldBeTicked.emplace_back(crash_reports_item.itemID,
                                                  [] { return SharedResourcePointer<CrashReporter>()->isEnabled(); });
    crash_reports_item.setTicked(mSettingsMenuItemsShouldBeTicked.back().second());
    crash_reports_item.setAction([this] {
        const SharedResourcePointer<CrashReporter> crash_reporter;
        crash_reporter->setEnabled(!crash_reporter->isEnabled());
        _refreshSettingsMenu();
    });
    crash_menu.addItem(crash_reports_item);

    auto open_crash_reports_item = PopupMenu::Item("Open crash reports folder");
    open_crash_reports_item.setID(++item_id);
    open_crash_reports_item.setEnabled(true);
    open_crash_reports_item.setAction([] { NNFileUtils::openDirectory(NNFileUtils::getCrashReportsDirectory()); });
    crash_menu.addItem(open_crash_reports_item);

    mSettingsMenu->addSubMenu("Crash reports", crash_menu);
#endif

    mSettingsMenu->addSeparator();

    PopupMenu logs_menu;
    PopupMenu log_level_menu;

    for (const auto& [level, label]: {std::pair {NnLogger::Level::Debug, "Debug"},
                                      std::pair {NnLogger::Level::Info, "Info"},
                                      std::pair {NnLogger::Level::Warning, "Warning"},
                                      std::pair {NnLogger::Level::Error, "Error"}}) {
        auto level_item = PopupMenu::Item(label);
        level_item.setID(++item_id);
        level_item.setEnabled(true);
        mSettingsMenuItemsShouldBeTicked.emplace_back(
            level_item.itemID, [item_level = level] { return NnLogger::getLevel() == item_level; });
        level_item.setTicked(mSettingsMenuItemsShouldBeTicked.back().second());
        level_item.setAction([this, item_level = level] {
            NnLogger::setLevel(item_level);
            NnGlobalSettings::setLogLevel(item_level);
            _refreshSettingsMenu();
        });
        log_level_menu.addItem(level_item);
    }

    logs_menu.addSubMenu("Log level", log_level_menu);

    auto open_logs_item = PopupMenu::Item("Open logs folder");
    open_logs_item.setID(++item_id);
    open_logs_item.setEnabled(true);
    open_logs_item.setAction([] { NNFileUtils::openDirectory(NNFileUtils::getLogsDirectory()); });
    logs_menu.addItem(open_logs_item);

    mSettingsMenu->addSubMenu("Logs", logs_menu);

    auto check_updates_item = PopupMenu::Item("Check for updates");
    check_updates_item.setID(++item_id);
    check_updates_item.setEnabled(true);
    check_updates_item.setTicked(false);
    check_updates_item.setAction([this] { mUpdateCheck->checkForUpdate(true); });
    mSettingsMenu->addSeparator();
    mSettingsMenu->addItem(check_updates_item);
}

void NeuralNoteMainView::_refreshSettingsMenu()
{
    // An item with no predicate of its own falls back to inDefault: unticked, and enabled.
    const auto evaluate =
        [](const std::vector<std::pair<int, std::function<bool()>>>& inPredicates, int inItemId, bool inDefault) {
            for (const auto& [item_id, predicate]: inPredicates) {
                if (item_id == inItemId && predicate != nullptr) {
                    return predicate();
                }
            }

            return inDefault;
        };

    for (PopupMenu::MenuItemIterator iterator(*mSettingsMenu, true); iterator.next();) {
        auto& item = iterator.getItem();
        item.setTicked(evaluate(mSettingsMenuItemsShouldBeTicked, item.itemID, false));
        item.setEnabled(evaluate(mSettingsMenuItemsShouldBeEnabled, item.itemID, true));
    }
}

void NeuralNoteMainView::_updateTooltipVisibility()
{
    if (NnGlobalSettings::getTooltipsVisible()) {
        if (mTooltipWindow == nullptr) {
            mTooltipWindow = std::make_unique<TooltipWindow>(this, 800);
            mTooltipWindow->setOpaque(false);
        }
    } else {
        mTooltipWindow = nullptr;
    }
}
