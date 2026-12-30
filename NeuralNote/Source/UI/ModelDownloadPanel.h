//
// Created by Damien Ronssin on 12.09.26.
//

#ifndef ModelDownloadPanel_h
#define ModelDownloadPanel_h

#include <array>
#include <functional>
#include <memory>
#include <optional>

#include <JuceHeader.h>

#include "ModelDownloader.h"
#include "NnFlatButton.h"
#include "NnPanel.h"

class NeuralNoteAudioProcessor;

/**
 * The model panel: a row per size. An installed row is picked by clicking it, and carries the tick
 * when it is the one transcriptions use; a missing one offers its download and shows its progress.
 *
 * The downloader announces its own changes. A timer covers what nothing announces: a checkpoint
 * added or removed in the file manager, and a model picked in another instance.
 */
class ModelDownloadPanel
    : public NnPanel
    , private juce::ChangeListener
    , private juce::Timer
{
public:
    explicit ModelDownloadPanel(NeuralNoteAudioProcessor& inProcessor);

    ~ModelDownloadPanel() override;

    static int getIdealWidth();

    static int getIdealHeight();

    /** Called when the models directory goes from holding no checkpoint to holding one, or back. */
    std::function<void()> onInstalledModelsChanged;

    /** Called when the model transcriptions use changes: picked here, or its checkpoint added or removed. */
    std::function<void()> onModelInUseChanged;

    /** Called when the cross is clicked. Hiding the panel is the owner's call. */
    std::function<void()> onCloseRequested;

    /** Called when the panel shows or hides. */
    std::function<void()> onVisibilityChanged;

    void setCloseButtonVisible(bool inVisible);

    void resized() override;

    void paint(juce::Graphics& g) override;

private:
    class Row;

    void visibilityChanged() override;

    void changeListenerCallback(juce::ChangeBroadcaster* inSource) override;

    void timerCallback() override;

    /** Reads the downloads, the models directory and the selection, and reports what changed. */
    void _refresh();

    /** The row of the model in use, or the first one. */
    juce::Component* getInitialFocus() override;

    /** Reads every size's status into its row. */
    void _updateRows();

    NeuralNoteAudioProcessor& mProcessor;

    std::array<std::unique_ptr<Row>, ALL_MODEL_SIZES.size()> mRows;

    NnFlatButton mCloseButton {"Close model panel"};
    NnFlatButton mOpenFolderButton {"Open models folder"};

    bool mHasInstalledModel = false;
    std::optional<ModelSize> mInUse;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModelDownloadPanel)
};

#endif // ModelDownloadPanel_h
