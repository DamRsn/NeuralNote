//
// Keyboard focus and screen reader helpers. The Nn base components use them, so that a component
// built on those needs no accessibility code of its own beyond a name.
//

#ifndef NnAccessibility_h
#define NnAccessibility_h

#include <JuceHeader.h>

namespace nn::accessibility
{
/**
 * Has the screen reader speak a message wherever the focus is. A newer message replaces an unspoken
 * older one.
 *
 * @param inSource Any component of the window to speak from.
 */
void announce(juce::Component& inSource, const juce::String& inMessage);

/**
 * announce() once the focus has had time to return from a native dialog. Until then, a screen
 * reader drops announcements.
 */
void announceAfterDialog(juce::Component& inSource, const juce::String& inMessage);

/** Tells the screen reader what juce::Button does not when a button's toggle state changes. */
void notifyToggleStateChanged(juce::Button& inButton);

/**
 * @return Whether the focus was moved by keyboard: it is on a component that clicks do not focus.
 */
bool isNavigatingByKeyboard();

/**
 * Focuses the closest component that takes the focus on a click, from inTarget up through its
 * parents. Buttons, sliders and readouts do not, so that Space still plays after a click on one.
 */
void focusFromClick(juce::Component* inTarget);

/** Moves the focus from a component that is being disabled to the closest one still usable. */
void handOffFocus(juce::Component& inComponent);

/**
 * Scrolls the closest viewport around a component, if any, vertically to show the whole item of its
 * list that holds the component.
 */
void scrollIntoView(juce::Component& inComponent);

/**
 * @return The state, marked for controls in a viewport as reachable when scrolled out of view.
 *         Screen readers are not told about them otherwise.
 */
juce::AccessibleState withOffscreenAccess(juce::AccessibleState inState, const juce::Component& inComponent);

/** A component that screen readers present as a group, named by its title. */
template <typename Base>
class Group : public Base
{
public:
    using Base::Base;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
    }
};
} // namespace nn::accessibility

#endif // NnAccessibility_h
