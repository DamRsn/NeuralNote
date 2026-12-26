//
// A viewport that keyboard and screen reader users can tell they are on.
//

#ifndef NnViewport_h
#define NnViewport_h

#include "NnAccessibility.h"
#include "NnLook.h"

/** A juce::Viewport read as a group named by its title, with a focus ring when Tab reaches it. */
class NnViewport : public nn::accessibility::Group<juce::Viewport>
{
public:
    void focusGained(FocusChangeType inCause) override
    {
        mShowsFocus = inCause == focusChangedByTabKey;
        repaint();
    }

    void focusLost(FocusChangeType) override
    {
        mShowsFocus = false;
        repaint();
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (mShowsFocus) {
            nn::drawFocusRing(g, *this, 0.0f);
        }
    }

private:
    bool mShowsFocus = false;
};

#endif // NnViewport_h
