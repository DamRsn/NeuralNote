//
// How far the loading of an audio file is.
//

#include "AudioLoadProgress.h"

#include "NnFonts.h"
#include "NnLook.h"
#include "PluginProcessor.h"

namespace
{
constexpr juce::uint32 SHOW_DELAY_MS = 200;
constexpr int CAPTION_HEIGHT = 12;
constexpr float CAPTION_TRACKING = 0.06f;
} // namespace

AudioLoadProgress::AudioLoadProgress(NeuralNoteAudioProcessor& inProcessor)
    : mProcessor(inProcessor)
    , mVBlankAttachment(this, [this] { _onVBlankCallback(); })
{
    setTitle("Audio loading progress");
    setInterceptsMouseClicks(false, false);
}

void AudioLoadProgress::visibilityChanged()
{
    mShownAtMs = juce::Time::getMillisecondCounter();
    mDisplayedPercent = -1;
}

juce::String AudioLoadProgress::getReadout() const
{
    return "Loading audio, " + juce::String(std::max(0, mDisplayedPercent)) + "%";
}

std::unique_ptr<juce::AccessibilityHandler> AudioLoadProgress::createAccessibilityHandler()
{
    return createProgressBarHandler(mDisplayedPercent);
}

void AudioLoadProgress::paint(juce::Graphics& g)
{
    if (mDisplayedPercent < 0) {
        return;
    }

    auto column = getLocalBounds().withSizeKeepingCentre(
        getWidth(), CAPTION_HEIGHT + nn::metrics::progressGap + nn::metrics::progressBarHeight);

    g.setColour(nn::colours::textScale);
    nn::drawTrackedText(g,
                        "LOADING AUDIO",
                        nn::fonts::meta(),
                        column.removeFromTop(CAPTION_HEIGHT).toFloat(),
                        juce::Justification::centred,
                        CAPTION_TRACKING);

    nn::drawProgressBar(g,
                        column.removeFromBottom(nn::metrics::progressBarHeight)
                            .withSizeKeepingCentre(nn::metrics::progressBarWidth, nn::metrics::progressBarHeight)
                            .toFloat(),
                        mDisplayedPercent);
}

void AudioLoadProgress::_onVBlankCallback()
{
    if (!isVisible() || juce::Time::getMillisecondCounter() - mShownAtMs < SHOW_DELAY_MS) {
        return;
    }

    const int percent = juce::roundToInt(100.0f * mProcessor.getSourceAudioManager()->getLoadProgress());

    if (percent == mDisplayedPercent) {
        return;
    }

    mDisplayedPercent = percent;
    repaint();

    if (auto* handler = getAccessibilityHandler()) {
        handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    }
}
