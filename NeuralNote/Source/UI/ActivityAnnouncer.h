//
// Speaks what the window shows happening, for screen reader users.
//

#ifndef ActivityAnnouncer_h
#define ActivityAnnouncer_h

#include <JuceHeader.h>

#include "PluginProcessor.h"

/**
 * Announces the audio being loaded or cleared, and a transcription's progress and outcome. All of
 * it is read off the processor, so the controls that cause it have nothing to announce themselves.
 */
class ActivityAnnouncer
{
public:
    /** @param inSource Any component of the window to speak from. */
    ActivityAnnouncer(NeuralNoteAudioProcessor& inProcessor, juce::Component& inSource);

    /** Announces what changed since the last call. To be called on every state change and progress update. */
    void update();

private:
    void _announceStateChange(State inPrevious);

    /** Speaks a new phase, then each further tenth of the transcription. */
    void _announceProgress(bool inHasJustStarted, bool inIsResumed);

    NeuralNoteAudioProcessor& mProcessor;
    juce::Component& mSource;

    // Starts as the current state: what happened before the window opened is not news.
    State mState;

    MuscriptorEngine::Phase mPhase = MuscriptorEngine::Phase::LoadingModel;
    int mTenths = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ActivityAnnouncer)
};

#endif // ActivityAnnouncer_h
