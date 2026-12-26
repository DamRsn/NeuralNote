//
// Base of every button in the UI.
//

#ifndef NnButton_h
#define NnButton_h

#include <JuceHeader.h>

/**
 * The keyboard and screen reader behaviour every button shares; subclasses only paint.
 *
 * Tab focuses it, with a ring around it, and Space or Return then presses it. A click does not
 * focus it, so the main view keeps hearing its shortcuts. Inside a viewport, it is scrolled into view
 * when focused.
 *
 * Screen readers call it by its title if it has one, else by its button text, which starts out as
 * the name given to the constructor.
 */
class NnButton : public juce::Button
{
public:
    explicit NnButton(const juce::String& inName, juce::AccessibilityRole inRole = juce::AccessibilityRole::button);

    void setCornerRadius(float inRadius);

    float getCornerRadius() const { return mCornerRadius; }

    bool keyPressed(const juce::KeyPress& inKey) override;

    void focusGained(FocusChangeType inCause) override;

    void enablementChanged() override;

    void buttonStateChanged() override;

    void paintOverChildren(juce::Graphics& g) override;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    const juce::AccessibilityRole mRole;

    float mCornerRadius = 0.0f;

    // buttonStateChanged is also called on hover and press.
    bool mLastToggleState = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NnButton)
};

#endif // NnButton_h
