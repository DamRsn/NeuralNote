//
// Created by Damien Ronssin on 12.08.26.
//

#include "InstrumentMenu.h"

#include "InstrumentInfo.h"
#include "InstrumentSelection.h"
#include "NnFonts.h"
#include "NnLook.h"
#include "PluginProcessor.h"

namespace
{
const juce::String TITLE = "ADD INSTRUMENT";
const juce::String FOOTER = "TICK TO INCLUDE IN TRANSCRIPTION";

constexpr float TITLE_TRACKING = 0.13f;
constexpr float FOOTER_TRACKING = 0.04f;

constexpr int SHADOW_RADIUS = 34;
constexpr int SHADOW_DROP = 14;
} // namespace

InstrumentMenu::InstrumentMenu(NeuralNoteAudioProcessor& inProcessor)
    : mProcessor(inProcessor)
{
    // Nothing is selected by default and that means the model chooses, which is worth naming rather
    // than leaving as the state you get by unticking everything.
    _addRow("Automatic (any instrument)", std::nullopt);

    for (const msl::InstrumentGroup group: msl::allInstrumentGroups()) {
        _addRow(instrumentDisplayForGroup(group).name, group);
    }

    mViewport.setViewedComponent(&mRowList, false);
    mViewport.setScrollBarsShown(true, false);

    auto& scrollbar = mViewport.getVerticalScrollBar();
    scrollbar.setColour(juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
    scrollbar.setColour(juce::ScrollBar::thumbColourId, nn::colours::scrollbarThumb);
    scrollbar.setColour(juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);

    mViewport.setWantsKeyboardFocus(false);
    addAndMakeVisible(mViewport);

    setTitle("Add instrument");

    // Taken on opening, so that Escape reaches this.
    setWantsKeyboardFocus(true);

    // Keeps Tab inside while the scrim covers everything else.
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
}

void InstrumentMenu::setPanelAnchor(juce::Point<int> inTopRight)
{
    mAnchor = inTopRight;
    resized();
}

juce::Rectangle<int> InstrumentMenu::_panelBounds() const
{
    const int list_height = juce::jmin(nn::metrics::menuListMaxHeight, _listHeight());
    const int height = nn::metrics::menuHeaderHeight + list_height + nn::metrics::menuFooterHeight;

    return {mAnchor.x - nn::metrics::menuWidth, mAnchor.y, nn::metrics::menuWidth, height};
}

void InstrumentMenu::resized()
{
    auto panel = _panelBounds();
    panel.removeFromTop(nn::metrics::menuHeaderHeight);
    panel.removeFromBottom(nn::metrics::menuFooterHeight);

    mViewport.setBounds(panel);
    mRowList.setSize(mViewport.getMaximumVisibleWidth(), _listHeight());

    int y = nn::metrics::menuListPadY;

    for (const auto& row: mRows) {
        row->setBounds(0, y, mRowList.getWidth(), nn::metrics::menuRowHeight);
        y += nn::metrics::menuRowHeight;
    }
}

void InstrumentMenu::paint(juce::Graphics& g)
{
    auto panel = _panelBounds();

    juce::DropShadow(nn::colours::popupShadow(), SHADOW_RADIUS, {0, SHADOW_DROP}).drawForRectangle(g, panel);

    g.setColour(nn::colours::popupBg);
    g.fillRoundedRectangle(panel.toFloat(), nn::metrics::menuCorner);

    const auto header = panel.withHeight(nn::metrics::menuHeaderHeight);
    nn::drawBottomBorder(g, header, nn::colours::divStrong);

    g.setColour(nn::colours::popupTitle);
    nn::drawTrackedText(g,
                        TITLE,
                        nn::fonts::sectionHeader(),
                        header.reduced(nn::metrics::menuPadX, 0).toFloat(),
                        juce::Justification::centredLeft,
                        TITLE_TRACKING);

    const auto footer = panel.removeFromBottom(nn::metrics::menuFooterHeight);

    // Rounded along the bottom only, so its fill follows the panel's corners instead of squaring
    // them off.
    juce::Path footer_shape;
    footer_shape.addRoundedRectangle(footer.toFloat().getX(),
                                     footer.toFloat().getY(),
                                     footer.toFloat().getWidth(),
                                     footer.toFloat().getHeight(),
                                     nn::metrics::menuCorner,
                                     nn::metrics::menuCorner,
                                     false,
                                     false,
                                     true,
                                     true);

    g.setColour(nn::colours::popupFooterBg);
    g.fillPath(footer_shape);

    nn::drawTopBorder(g, footer, nn::colours::divStrong);

    g.setColour(nn::colours::textFainter);
    nn::drawTrackedText(g,
                        FOOTER,
                        nn::fonts::meta(),
                        footer.reduced(nn::metrics::menuPadX, 0).toFloat(),
                        juce::Justification::centredLeft,
                        FOOTER_TRACKING);

    g.setColour(nn::colours::popupBorder);
    g.drawRoundedRectangle(_panelBounds().toFloat().reduced(0.5f), nn::metrics::menuCorner, 1.0f);
}

void InstrumentMenu::mouseDown(const juce::MouseEvent& inEvent)
{
    // Everything outside the panel is the scrim. Clicks on the header and the footer land here too,
    // and are meant to do nothing.
    if (!_panelBounds().contains(inEvent.getPosition()) && onDismiss != nullptr) {
        onDismiss();
    }
}

bool InstrumentMenu::keyPressed(const juce::KeyPress& inKey)
{
    if (inKey == juce::KeyPress::escapeKey && onDismiss != nullptr) {
        onDismiss();
        return true;
    }

    return false;
}

void InstrumentMenu::visibilityChanged()
{
    _updateTicks();
}

juce::Component* InstrumentMenu::getInitialFocus()
{
    const auto ticked =
        std::find_if(mRows.begin(), mRows.end(), [](const auto& inRow) { return inRow->getToggleState(); });

    return ticked != mRows.end() ? ticked->get() : mRows.front().get();
}

void InstrumentMenu::_addRow(const juce::String& inName, std::optional<msl::InstrumentGroup> inGroup)
{
    auto row = std::make_unique<Row>(inName, inGroup);

    row->onClick = [this, inGroup] {
        juce::ValueTree& state = mProcessor.getValueTree();

        if (inGroup.has_value()) {
            InstrumentSelection::toggle(state, *inGroup);
        } else {
            InstrumentSelection::clear(state);
        }

        _updateTicks();
    };

    mRowList.addAndMakeVisible(*row);
    mRows.push_back(std::move(row));
}

void InstrumentMenu::_updateTicks()
{
    const std::vector<msl::InstrumentGroup> selected = InstrumentSelection::get(mProcessor.getValueTree());

    for (const auto& row: mRows) {
        const bool ticked = row->group.has_value()
                                ? std::find(selected.begin(), selected.end(), *row->group) != selected.end()
                                : selected.empty();

        row->setToggleState(ticked, juce::dontSendNotification);
    }
}

int InstrumentMenu::_listHeight() const
{
    return static_cast<int>(mRows.size()) * nn::metrics::menuRowHeight + 2 * nn::metrics::menuListPadY;
}

InstrumentMenu::Row::Row(const juce::String& inName, std::optional<msl::InstrumentGroup> inGroup)
    : NnListRow(inName, Selection::multiple)
    , group(inGroup)
{
}

void InstrumentMenu::Row::paintButton(juce::Graphics& g, bool inIsHighlighted, bool inIsDown)
{
    juce::ignoreUnused(inIsDown);

    const bool ticked = getToggleState();

    if (inIsHighlighted) {
        g.fillAll(nn::colours::popupRowHover);
    }

    auto row = getLocalBounds().reduced(nn::metrics::menuPadX, 0);

    nn::drawCheckbox(g, row.removeFromRight(nn::metrics::checkboxSize), ticked);

    g.setColour(ticked ? nn::colours::popupItemTicked : nn::colours::popupItem);
    g.setFont(ticked ? nn::fonts::menuItemTicked() : nn::fonts::menuItem());
    g.drawText(getName(), row.withTrimmedRight(nn::metrics::menuPadX), juce::Justification::centredLeft, true);
}
