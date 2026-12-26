//
// Base of the panels that open over the main view.
//

#include "NnPanel.h"

void NnPanel::setVisible(bool inVisible)
{
    if (inVisible == isVisible()) {
        return;
    }

    const bool by_keyboard = nn::accessibility::isNavigatingByKeyboard();

    if (inVisible) {
        mFocusBefore = by_keyboard ? getCurrentlyFocusedComponent() : nullptr;
        juce::Component::setVisible(true);

        auto* target = by_keyboard ? getInitialFocus() : this;

        if (target != nullptr && target->getWantsKeyboardFocus() && target->isShowing()) {
            target->grabKeyboardFocus();
        }

        return;
    }

    const bool give_back = by_keyboard && hasKeyboardFocus(true);
    juce::Component::setVisible(false);

    if (give_back && mFocusBefore != nullptr && mFocusBefore->isShowing()) {
        mFocusBefore->grabKeyboardFocus();
    }
}
