//
// Base of every button in the UI.
//

#include "NnButton.h"

#include "NnAccessibility.h"
#include "NnLook.h"

namespace
{
/** JUCE's own handler adds a read-only value to toggles, which has NVDA say "read only" on each. */
class ButtonHandler : public juce::AccessibilityHandler
{
public:
    ButtonHandler(juce::Button& inButton, juce::AccessibilityRole inRole)
        : juce::AccessibilityHandler(inButton,
                                     inRole,
                                     juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press,
                                                                            [&inButton] { inButton.triggerClick(); }))
        , mButton(inButton)
    {
    }

    juce::AccessibleState getCurrentState() const override
    {
        const auto state =
            nn::accessibility::withOffscreenAccess(juce::AccessibilityHandler::getCurrentState(), mButton);

        if (!mButton.isToggleable()) {
            return state;
        }

        return mButton.getToggleState() ? state.withCheckable().withChecked() : state.withCheckable();
    }

    juce::String getTitle() const override
    {
        const juce::String title = mButton.getTitle();
        return title.isNotEmpty() ? title : mButton.getButtonText();
    }

    juce::String getHelp() const override { return mButton.getTooltip(); }

private:
    juce::Button& mButton;
};
} // namespace

NnButton::NnButton(const juce::String& inName, juce::AccessibilityRole inRole)
    : juce::Button(inName)
    , mRole(inRole)
{
    setMouseClickGrabsKeyboardFocus(false);
}

void NnButton::setCornerRadius(float inRadius)
{
    mCornerRadius = inRadius;
    repaint();
}

bool NnButton::keyPressed(const juce::KeyPress& inKey)
{
    if (inKey == juce::KeyPress::spaceKey) {
        triggerClick();
        return true;
    }

    return juce::Button::keyPressed(inKey);
}

void NnButton::focusGained(FocusChangeType inCause)
{
    juce::Button::focusGained(inCause);
    nn::accessibility::scrollIntoView(*this);
}

void NnButton::enablementChanged()
{
    juce::Button::enablementChanged();

    if (!isEnabled() && hasKeyboardFocus(false)) {
        nn::accessibility::handOffFocus(*this);
    }
}

void NnButton::buttonStateChanged()
{
    if (getToggleState() != mLastToggleState) {
        mLastToggleState = getToggleState();
        nn::accessibility::notifyToggleStateChanged(*this);
    }
}

void NnButton::paintOverChildren(juce::Graphics& g)
{
    nn::drawFocusRing(g, *this, mCornerRadius);
}

std::unique_ptr<juce::AccessibilityHandler> NnButton::createAccessibilityHandler()
{
    return std::make_unique<ButtonHandler>(*this, mRole);
}
