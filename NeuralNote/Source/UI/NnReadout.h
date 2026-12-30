//
// Base of the components that paint text for the user to read.
//

#ifndef NnReadout_h
#define NnReadout_h

#include <JuceHeader.h>

/** Painted text that Tab can reach, and that screen readers read out. */
class NnReadout : public juce::Component
{
public:
    NnReadout();

    /** The text as a screen reader says it, asked for each time it is read. */
    virtual juce::String getReadout() const = 0;

    void focusGained(FocusChangeType inCause) override;

    void focusLost(FocusChangeType inCause) override;

    void paintOverChildren(juce::Graphics& g) override;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

protected:
    /**
     * For a readout that is a progress bar.
     * @param inPercent Read each time a screen reader asks, so it has to outlive the handler.
     */
    std::unique_ptr<juce::AccessibilityHandler> createProgressBarHandler(const int& inPercent);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NnReadout)
};

#endif // NnReadout_h
