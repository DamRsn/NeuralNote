//
// Created by Damien Ronssin on 07.08.26.
//

#ifndef TopBar_h
#define TopBar_h

#include <array>
#include <optional>

#include <JuceHeader.h>

#include "NnFlatButton.h"
#include "NnFlatSlider.h"
#include "TimeDisplay.h"

class NeuralNoteAudioProcessor;

/**
 * The window's top strip: wordmark, transport, position readout, model, mix, output level, the
 * passthrough mute and the settings button.
 */
class TopBar
    : public juce::Component
    , private juce::Timer
{
public:
    explicit TopBar(NeuralNoteAudioProcessor& inProcessor);

    void paint(juce::Graphics& g) override;

    void resized() override;

    /** Re-derives which transport buttons are live from the processor's state. */
    void updateEnablements();

    /** Pulls the play toggle back into step with what the player is actually doing. */
    void syncPlayToggle();

    /**
     * Dims the mix pill while there is no synth side to balance against -- the Player is what
     * actually holds the mix to the source. To be called when the notes change.
     */
    void refreshMixAvailability();

    NnFlatButton& getBackButton() { return mBackButton; }

    NnFlatButton& getPlayPauseButton() { return mPlayPauseButton; }

    NnFlatButton& getRecordButton() { return mRecordButton; }

    NnFlatButton& getLoopButton() { return mLoopButton; }

    NnFlatButton& getFollowButton() { return mFollowButton; }

    NnFlatButton& getMuteButton() { return mMuteButton; }

    NnFlatButton& getSettingsButton() { return mSettingsButton; }

    NnFlatButton& getModelButton() { return mModelButton; }

    /**
     * Names the model a transcription would use, and lights the button while the model panel is up.
     * Cheap to call often: it acts only on a change.
     */
    void syncModelButton(bool inModelPanelVisible);

private:
    void _paintMixPill(juce::Graphics& g, float inAlpha) const;

    void _paintVolumePill(juce::Graphics& g, float inAlpha) const;

    /** Watches the play state, which the audio thread changes when playback reaches the end. */
    void timerCallback() override;

    bool _hasTranscription() const;

    NeuralNoteAudioProcessor& mProcessor;

    NnFlatButton mBackButton {"Back to start"};
    NnFlatButton mPlayPauseButton {"Play"};
    NnFlatButton mLoopButton {"Loop"};
    NnFlatButton mFollowButton {"Follow playhead"};
    NnFlatButton mRecordButton {"Record"};

    // Which of the two icons mPlayPauseButton is carrying, so the timer can skip setting
    // an icon that is already there. The constructor sets play.
    bool mShowingPauseIcon = false;

    TimeDisplay mTimeDisplay;

    NnFlatButton mModelButton {"Model"};
    juce::String mModelButtonLabel;

    NnFlatSlider mMixSlider {"Mix"};
    NnFlatSlider mMasterGainSlider {"Output volume"};

    NnFlatButton mMuteButton {"Mute"};
    NnFlatButton mSettingsButton {"Settings"};

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mMuteAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mMasterGainAttachment;

    juce::Rectangle<int> mMixPill;
    juce::Rectangle<int> mVolumePill;

    // The rules between the four groups: transport, time, model, and levels with settings.
    std::array<int, 3> mRuleXs {};

    // Unset until first evaluated, so the opening refresh always applies.
    std::optional<bool> mMixHeldToOriginal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TopBar)
};

#endif // TopBar_h
