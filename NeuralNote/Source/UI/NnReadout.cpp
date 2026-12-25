//
// Base of the components that paint text for the user to read.
//

#include "NnReadout.h"

#include "NnLook.h"

namespace
{
class ReadoutHandler : public juce::AccessibilityHandler
{
public:
    explicit ReadoutHandler(NnReadout& inReadout)
        : juce::AccessibilityHandler(inReadout, juce::AccessibilityRole::staticText)
        , mReadout(inReadout)
    {
    }

    juce::String getTitle() const override { return mReadout.getReadout(); }

private:
    NnReadout& mReadout;
};
} // namespace

NnReadout::NnReadout()
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
}

void NnReadout::focusGained(FocusChangeType)
{
    repaint();
}

void NnReadout::focusLost(FocusChangeType)
{
    repaint();
}

void NnReadout::paintOverChildren(juce::Graphics& g)
{
    nn::drawFocusRing(g, *this, static_cast<float>(nn::metrics::controlCorner));
}

std::unique_ptr<juce::AccessibilityHandler> NnReadout::createAccessibilityHandler()
{
    return std::make_unique<ReadoutHandler>(*this);
}
