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

class ProgressValue : public juce::AccessibilityValueInterface
{
public:
    ProgressValue(const NnReadout& inReadout, const int& inPercent)
        : mReadout(inReadout)
        , mPercent(inPercent)
    {
    }

    bool isReadOnly() const override { return true; }

    double getCurrentValue() const override { return std::max(0, mPercent); }

    juce::String getCurrentValueAsString() const override { return mReadout.getReadout(); }

    void setValue(double) override {}

    void setValueAsString(const juce::String&) override {}

    AccessibleValueRange getRange() const override { return {{0.0, 100.0}, 1.0}; }

private:
    const NnReadout& mReadout;
    const int& mPercent;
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

std::unique_ptr<juce::AccessibilityHandler> NnReadout::createProgressBarHandler(const int& inPercent)
{
    return std::make_unique<juce::AccessibilityHandler>(
        *this,
        juce::AccessibilityRole::progressBar,
        juce::AccessibilityActions {},
        juce::AccessibilityHandler::Interfaces {std::make_unique<ProgressValue>(*this, inPercent)});
}
