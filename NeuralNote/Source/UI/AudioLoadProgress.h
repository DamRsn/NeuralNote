//
// How far the loading of an audio file is.
//

#ifndef AudioLoadProgress_h
#define AudioLoadProgress_h

#include <JuceHeader.h>

#include "NnReadout.h"

class NeuralNoteAudioProcessor;

/** A caption over a bar. Paints nothing at first, so that a short load does not flash. */
class AudioLoadProgress : public NnReadout
{
public:
    explicit AudioLoadProgress(NeuralNoteAudioProcessor& inProcessor);

    void paint(juce::Graphics& g) override;

    void visibilityChanged() override;

    juce::String getReadout() const override;

    /** A progress bar rather than plain text. */
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void _onVBlankCallback();

    NeuralNoteAudioProcessor& mProcessor;

    juce::VBlankAttachment mVBlankAttachment;

    juce::uint32 mShownAtMs = 0;

    // Negative until there is something to paint.
    int mDisplayedPercent = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioLoadProgress)
};

#endif // AudioLoadProgress_h
