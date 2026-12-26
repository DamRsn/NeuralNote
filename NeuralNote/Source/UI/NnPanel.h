//
// Base of the panels that open over the main view.
//

#ifndef NnPanel_h
#define NnPanel_h

#include "NnAccessibility.h"

/**
 * A panel that takes the focus along when it is opened by keyboard, and gives it back on closing.
 * Opened by mouse, it leaves the focus alone, unless the panel wants it for itself.
 */
class NnPanel : public nn::accessibility::Group<juce::Component>
{
public:
    void setVisible(bool inVisible) override;

protected:
    /** The control the focus goes to when the panel is opened by keyboard. */
    virtual juce::Component* getInitialFocus() = 0;

private:
    juce::Component::SafePointer<juce::Component> mFocusBefore;
};

#endif // NnPanel_h
