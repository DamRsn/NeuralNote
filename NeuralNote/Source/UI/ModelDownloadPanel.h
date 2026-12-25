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

class NeuralNoteAudioProcessor;

/**
 * The model panel: a row per size. An installed row is picked by clicking it, and carries the tick
 * when it is the one transcriptions use; a missing one offers its download and shows its progress.
 *
 * Polls rather than being told, because a checkpoint can also arrive or go through the file
 * manager or another instance, and the selection lives in the global settings.
 */
class ModelDownloadPanel
    : public juce::Component
    , private juce::Timer
{
public:
    explicit ModelDownloadPanel(NeuralNoteAudioProcessor& inProcessor);

    static int getIdealWidth();

    static int getIdealHeight();

    /** Called when the models directory goes from holding no checkpoint to holding one, or back. */
    std::function<void()> onInstalledModelsChanged;

    /** Called when the model transcriptions use changes: picked here, or its checkpoint added or removed. */
    std::function<void()> onModelInUseChanged;

    /** Called when the cross is clicked. Hiding the panel is the owner's call. */
    std::function<void()> onCloseRequested;

    void setCloseButtonVisible(bool inVisible);

    void resized() override;

    void paint(juce::Graphics& g) override;

    void mouseMove(const juce::MouseEvent& inEvent) override;

    void mouseExit(const juce::MouseEvent& inEvent) override;

    void mouseUp(const juce::MouseEvent& inEvent) override;

    bool keyPressed(const juce::KeyPress& inKey) override;

    void visibilityChanged() override;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    /**
     * A row as a screen reader sees it: a check box named after the model, ticked for the model in
     * use. Invisible and transparent to the mouse; the panel draws the rows and takes their clicks.
     * Up/Down move between rows, Space or Return picks the model, or downloads one not installed.
     */
    class RowItem : public juce::ToggleButton
    {
    public:
        RowItem(ModelDownloadPanel& inOwner, int inRow);

        void paintButton(juce::Graphics& g, bool inIsHighlighted, bool inIsDown) override;

        bool keyPressed(const juce::KeyPress& inKey) override;

        void focusGained(FocusChangeType inCause) override;

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    private:
        ModelDownloadPanel& mOwner;
        const int mRow;
    };

    struct Row {
        Row(ModelSize inModelSize, ModelDownloadPanel& inOwner, int inRow);

        const ModelSize modelSize;
        RowItem item;
        NnFlatButton downloadButton;
        NnFlatButton cancelButton;
        ModelDownloader::Status status;
        bool isInstalled = false;
        bool isInUse = false;

        // How many quarters of the running download have been spoken, so each is said once.
        int announcedQuarters = 0;

        // The row's background; everything else in it is laid out inside this.
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;

    /**
     * Reads every size's status and shows the controls that fit it.
     * @return Whether anything drawn changed.
     */
    bool _updateRows(bool inForce);

    /** @return The index of the row under inPosition, or -1. */
    int _rowAt(juce::Point<int> inPosition) const;

    /** What a click on the row does, and for a model not installed, what its Download button does. */
    void _pickRow(int inRow);

    void _focusRow(int inRow);

    /**
     * Speaks a download's milestones and its end, which the screen reader would otherwise only
     * hear on coming back to the row. Called before the row takes inStatus on.
     */
    void _announceDownload(Row& inRow, const ModelDownloader::Status& inStatus, bool inIsInstalled);

    /** The row's name, size and state, for a screen reader; the tick is its toggle state. */
    juce::String _describeRow(const Row& inRow) const;

    NeuralNoteAudioProcessor& mProcessor;

    std::array<std::unique_ptr<Row>, ALL_MODEL_SIZES.size()> mRows;

    NnFlatButton mCloseButton {"CloseModelPanel"};
    NnFlatButton mOpenFolderButton {"OpenModelsFolder"};

    bool mHasInstalledModel = false;
    std::optional<ModelSize> mInUse;
    int mHoveredRow = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModelDownloadPanel)
};

#endif // ModelDownloadPanel_h
