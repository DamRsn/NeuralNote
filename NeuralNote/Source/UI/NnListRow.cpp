//
// A row of a list the user ticks or picks from.
//

#include "NnListRow.h"

NnListRow::NnListRow(const juce::String& inName, Selection inSelection)
    : NnButton(inName,
               inSelection == Selection::single ? juce::AccessibilityRole::radioButton
                                                : juce::AccessibilityRole::toggleButton)
{
    setToggleable(true);
}

bool NnListRow::keyPressed(const juce::KeyPress& inKey)
{
    const bool is_up = inKey == juce::KeyPress::upKey;
    const bool is_down = inKey == juce::KeyPress::downKey;
    const bool is_home = inKey == juce::KeyPress::homeKey;

    if (!is_up && !is_down && !is_home && inKey != juce::KeyPress::endKey) {
        return NnButton::keyPressed(inKey);
    }

    std::vector<NnListRow*> rows;

    for (auto* sibling: getParentComponent()->getChildren()) {
        if (auto* row = dynamic_cast<NnListRow*>(sibling)) {
            rows.push_back(row);
        }
    }

    const auto current = std::find(rows.begin(), rows.end(), this);
    NnListRow* target = rows.back();

    if (is_home) {
        target = rows.front();
    } else if (is_up) {
        target = current == rows.begin() ? this : *std::prev(current);
    } else if (is_down) {
        target = std::next(current) == rows.end() ? this : *std::next(current);
    }

    target->grabKeyboardFocus();
    return true;
}

void NnListRow::focusGained(FocusChangeType inCause)
{
    NnButton::focusGained(inCause);

    if (auto* viewport = findParentComponentOfClass<juce::Viewport>()) {
        const auto row = viewport->getViewedComponent()->getLocalArea(this, getLocalBounds());
        const auto view = viewport->getViewArea();
        const int lowest = row.getY();
        const int highest = std::min(row.getBottom() - view.getHeight(), lowest);

        viewport->setViewPosition(view.getX(), juce::jlimit(highest, lowest, view.getY()));
    }
}
