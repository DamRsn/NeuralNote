//
// Created by Damien Ronssin on 12.09.26.
//

#include "ModelDownloadPanel.h"

#include "NeuralNoteTooltips.h"
#include "NnAccessibility.h"
#include "NNFileUtils.h"
#include "NnFonts.h"
#include "NnGlobalSettings.h"
#include "NnIcons.h"
#include "NnListRow.h"
#include "NnLook.h"
#include "PluginProcessor.h"

namespace
{
constexpr int PANEL_WIDTH = 440;
constexpr float PANEL_CORNER = 8.0f;

// Header, rows' contents and footer all start here, so they share one left edge.
constexpr int CONTENT_X = 20;

constexpr int PAD_TOP = 16;
constexpr int PAD_BOTTOM = 14;
constexpr int TITLE_HEIGHT = 18;
constexpr int SUBTITLE_HEIGHT = 16;
constexpr int HEADER_GAP = 10;

// A row's background reaches closer to the panel's edge than its contents do.
constexpr int ROW_INSET_X = 10;
constexpr int ROW_HEIGHT = 46;
constexpr int ROW_GAP = 2;
constexpr float ROW_CORNER = 6.0f;
constexpr int ROW_NAME_TOP = 8;
constexpr int ROW_META_TOP = 26;
constexpr int ROW_LINE_HEIGHT = 14;
constexpr int CHECKBOX_GAP = 12;

// Wide enough for a progress bar, its percentage and the cross, and every other control is
// right-aligned in the same column.
constexpr int CONTROL_COLUMN_WIDTH = 172;
constexpr int CONTROL_GAP = 10;
constexpr int PERCENT_WIDTH = 32;

constexpr int FOOTER_GAP = 10;
constexpr int BUTTON_HEIGHT = 26;
constexpr float ICON_SIZE = 13.0f;
constexpr float BAR_CORNER = 2.0f;
constexpr int POLL_HZ = 1;

const juce::String VERIFYING_CAPTION = "VERIFYING";
constexpr float CAPTION_TRACKING = 0.06f;

/** Relative to the other sizes: they are the same model at three scales. dettato is another model. */
juce::String hintFor(ModelSize inModelSize)
{
    switch (inModelSize) {
        case ModelSize::Small:
            return "Fastest";
        case ModelSize::Medium:
            return "Recommended";
        case ModelSize::Large:
            return "Largest, slowest";
        case ModelSize::Dettato:
            return "New";
    }

    return {};
}

int percentOf(const ModelDownloader::Status& inStatus)
{
    return juce::roundToInt(100.0f * inStatus.getProgress());
}

/** e.g. "618 MB", "2.7 GB". */
juce::String formatSize(juce::int64 inNumBytes)
{
    if (inNumBytes >= 1'000'000'000) {
        return juce::String(static_cast<double>(inNumBytes) / 1.0e9, 1) + " GB";
    }

    return juce::String(juce::roundToInt(static_cast<double>(inNumBytes) / 1.0e6)) + " MB";
}

/** A row's contents: its background minus the inset that lines them up with the header. */
juce::Rectangle<int> contentOf(juce::Rectangle<int> inRowBounds)
{
    return inRowBounds.reduced(CONTENT_X - ROW_INSET_X, 0);
}
} // namespace

/**
 * One model: picked by pressing it once installed. Until then it offers the download, and shows its
 * progress.
 */
class ModelDownloadPanel::Row : public NnListRow
{
public:
    Row(ModelSize inModelSize, std::function<void()> inOnDownload, std::function<void()> inOnCancel);

    /** Takes on what is known of the model, and speaks a download's milestones. */
    void update(const ModelDownloader::Status& inStatus, bool inIsInstalled, bool inIsInUse);

    void resized() override;

    void paintButton(juce::Graphics& g, bool inIsHighlighted, bool inIsDown) override;

    const ModelSize modelSize;

private:
    /** The model's name, state and size, as a screen reader says it. */
    juce::String _describe() const;

    void _announceDownload(const ModelDownloader::Status& inStatus, bool inIsInstalled);

    NnFlatButton mDownloadButton {"Download"};
    NnFlatButton mCancelButton {"Stop"};
    ModelDownloader::Status mStatus;
    bool mIsInstalled = false;
};

ModelDownloadPanel::Row::Row(ModelSize inModelSize,
                             std::function<void()> inOnDownload,
                             std::function<void()> inOnCancel)
    : NnListRow(modelSizeToDisplayName(inModelSize), Selection::single)
    , modelSize(inModelSize)
{
    setCornerRadius(ROW_CORNER);

    // The Transcribe button's colours: it is the same call to action, one step earlier.
    mDownloadButton.setIcon(nn::icons::downloadStroked, NnFlatButton::IconStyle::stroked, ICON_SIZE);
    mDownloadButton.setPadding(10, 12, 7);
    mDownloadButton.setCornerRadius(static_cast<float>(nn::metrics::controlCorner));
    mDownloadButton.setColour(NnFlatButton::backgroundColourId, nn::colours::ctaFill());
    mDownloadButton.setColour(NnFlatButton::outlineColourId, nn::colours::ctaBorder);
    mDownloadButton.setColour(NnFlatButton::iconColourId, nn::colours::ctaText);
    mDownloadButton.setColour(NnFlatButton::textColourId, nn::colours::ctaText);
    mDownloadButton.onClick = std::move(inOnDownload);
    addChildComponent(mDownloadButton);

    mCancelButton.setIcon(nn::icons::crossStroked, NnFlatButton::IconStyle::stroked, nn::metrics::cancelGlyphSize);
    mCancelButton.setCornerRadius(4.0f);
    mCancelButton.setTooltip(NeuralNoteTooltips::stop_model_download);
    mCancelButton.setTitle("Stop downloading " + getName());
    mCancelButton.onClick = std::move(inOnCancel);
    addChildComponent(mCancelButton);
}

void ModelDownloadPanel::Row::update(const ModelDownloader::Status& inStatus, bool inIsInstalled, bool inIsInUse)
{
    const bool changed = inIsInstalled != mIsInstalled || inIsInUse != getToggleState()
                         || inStatus.phase != mStatus.phase || percentOf(inStatus) != percentOf(mStatus)
                         || (inStatus.downloadedBytes > 0) != (mStatus.downloadedBytes > 0)
                         || inStatus.totalBytes != mStatus.totalBytes || inStatus.errorMessage != mStatus.errorMessage;

    _announceDownload(inStatus, inIsInstalled);

    mStatus = inStatus;
    mIsInstalled = inIsInstalled;

    if (!changed) {
        return;
    }

    setTitle(_describe());
    setToggleState(inIsInUse, juce::dontSendNotification);
    setMouseCursor(mIsInstalled ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);

    const juce::String action = mStatus.phase == ModelDownloader::Phase::Failed ? "Retry"
                                : mStatus.downloadedBytes > 0                   ? "Resume"
                                                                                : "Download";
    mDownloadButton.setLabel(action, nn::fonts::buttonLabel());
    mDownloadButton.setTitle(action + " " + getName());
    mDownloadButton.setVisible(!mIsInstalled && !mStatus.isBusy());
    mCancelButton.setVisible(!mIsInstalled && mStatus.phase == ModelDownloader::Phase::Downloading);

    // A relabelled button is a resized one.
    resized();
    repaint();
}

void ModelDownloadPanel::Row::resized()
{
    const auto column = contentOf(getLocalBounds()).removeFromRight(CONTROL_COLUMN_WIDTH);

    const int button_width = mDownloadButton.getIdealWidth();
    mDownloadButton.setBounds(
        column.withLeft(column.getRight() - button_width).withSizeKeepingCentre(button_width, BUTTON_HEIGHT));

    mCancelButton.setBounds(column.withLeft(column.getRight() - nn::metrics::cancelHitSize)
                                .withSizeKeepingCentre(nn::metrics::cancelHitSize, nn::metrics::cancelHitSize));
}

void ModelDownloadPanel::Row::paintButton(juce::Graphics& g, bool inIsHighlighted, bool inIsDown)
{
    juce::ignoreUnused(inIsDown);

    if (getToggleState()) {
        g.setColour(nn::colours::accentFillActive());
        g.fillRoundedRectangle(getLocalBounds().toFloat(), getCornerRadius());
    } else if (mIsInstalled && inIsHighlighted) {
        g.setColour(nn::colours::popupRowHover);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), getCornerRadius());
    }

    auto content = contentOf(getLocalBounds());

    nn::drawCheckbox(g,
                     content.removeFromLeft(nn::metrics::checkboxSize),
                     getToggleState(),
                     mIsInstalled ? 1.0f : nn::DISABLED_ALPHA);
    content.removeFromLeft(CHECKBOX_GAP);

    // What the controls on the right leave for the name and the line under it.
    auto column = content;
    column.removeFromLeft(content.getWidth() - CONTROL_COLUMN_WIDTH);
    auto text = content;

    if (mIsInstalled) {
        // Nothing on the right: the whole row is the control.
    } else if (mStatus.phase == ModelDownloader::Phase::Downloading) {
        text.setRight(column.getX() - CONTROL_GAP);

        column.removeFromRight(nn::metrics::cancelHitSize + CONTROL_GAP);

        g.setColour(nn::colours::progressText);
        g.setFont(nn::fonts::statusBar());
        g.drawText(juce::String(percentOf(mStatus)) + "%",
                   column.removeFromRight(PERCENT_WIDTH),
                   juce::Justification::centredRight);

        column.removeFromRight(CONTROL_GAP);

        const auto bar = column.withSizeKeepingCentre(column.getWidth(), nn::metrics::progressBarHeight).toFloat();

        g.setColour(nn::colours::progressTrack);
        g.fillRoundedRectangle(bar, BAR_CORNER);

        const float filled = bar.getWidth() * mStatus.getProgress();

        if (filled > 0.0f) {
            g.setColour(nn::colours::progressFill);
            g.fillRoundedRectangle(bar.withWidth(std::max(filled, 2.0f * BAR_CORNER)), BAR_CORNER);
        }
    } else if (mStatus.phase == ModelDownloader::Phase::Verifying) {
        text.setRight(column.getX() - CONTROL_GAP);

        g.setColour(nn::colours::progressText);
        nn::drawTrackedText(g,
                            VERIFYING_CAPTION,
                            nn::fonts::statusBar(),
                            column.toFloat(),
                            juce::Justification::centredRight,
                            CAPTION_TRACKING);
    } else {
        // Up to the button rather than the column, so an error message gets what room there is.
        text.setRight(mDownloadButton.getX() - CONTROL_GAP);
    }

    g.setColour(getToggleState() ? nn::colours::popupItemTicked
                : mIsInstalled   ? nn::colours::popupItem
                                 : nn::colours::textLabel);
    g.setFont(getToggleState() ? nn::fonts::menuItemTicked() : nn::fonts::instrumentName());
    g.drawText(modelSizeToDisplayName(modelSize),
               text.withTrimmedTop(ROW_NAME_TOP).withHeight(ROW_LINE_HEIGHT),
               juce::Justification::centredLeft,
               true);

    const bool failed = !mIsInstalled && mStatus.phase == ModelDownloader::Phase::Failed;
    const bool busy = !mIsInstalled && mStatus.isBusy();
    const juce::String separator = "  " + nn::separatorDot() + "  ";

    const juce::String meta = failed ? mStatus.errorMessage
                              : busy ? formatSize(mStatus.downloadedBytes) + " of " + formatSize(mStatus.totalBytes)
                                     : formatSize(mStatus.totalBytes) + separator + hintFor(modelSize);

    g.setColour(failed ? nn::colours::warn : nn::colours::textFaint);
    g.setFont(nn::fonts::meta());
    g.drawText(
        meta, text.withTrimmedTop(ROW_META_TOP).withHeight(ROW_LINE_HEIGHT), juce::Justification::centredLeft, true);
}

juce::String ModelDownloadPanel::Row::_describe() const
{
    juce::StringArray parts {getName()};

    // Without the percentage, which would be read out each time it changed.
    if (mIsInstalled) {
        parts.add(hintFor(modelSize));
    } else if (mStatus.phase == ModelDownloader::Phase::Downloading) {
        parts.add("downloading");
    } else if (mStatus.phase == ModelDownloader::Phase::Verifying) {
        parts.add("verifying the download");
    } else if (mStatus.phase == ModelDownloader::Phase::Failed) {
        parts.add("download failed: " + mStatus.errorMessage);
    } else {
        parts.addArray({"not installed", hintFor(modelSize)});
    }

    parts.add(formatSize(mStatus.totalBytes));

    return parts.joinIntoString(", ");
}

void ModelDownloadPanel::Row::_announceDownload(const ModelDownloader::Status& inStatus, bool inIsInstalled)
{
    const bool was_downloading = mStatus.phase == ModelDownloader::Phase::Downloading;
    const int quarters = percentOf(inStatus) / 25;

    if (was_downloading && inStatus.phase == ModelDownloader::Phase::Downloading) {
        if (quarters > percentOf(mStatus) / 25 && quarters < 4) {
            nn::accessibility::announce(*this, getName() + ", " + juce::String(25 * quarters) + "%");
        }
    } else if (mStatus.isBusy() && !inStatus.isBusy()) {
        nn::accessibility::announce(*this,
                                    getName()
                                        + (inIsInstalled ? juce::String(" model downloaded")
                                           : inStatus.phase == ModelDownloader::Phase::Failed
                                               ? " download failed: " + inStatus.errorMessage
                                               : juce::String(" download stopped")));
    }
}

ModelDownloadPanel::ModelDownloadPanel(NeuralNoteAudioProcessor& inProcessor)
    : mProcessor(inProcessor)
{
    for (const ModelSize size: ALL_MODEL_SIZES) {
        auto row = std::make_unique<Row>(
            size,
            [this, size] {
                mProcessor.getModelDownloader().start(size);
                _refresh();
            },
            [this, size] { mProcessor.getModelDownloader().cancel(size); });

        row->onClick = [this, size] {
            if (NNFileUtils::isModelInstalled(size) && mInUse != size) {
                NnGlobalSettings::setModelSize(size);
                _refresh();
            }
        };
        addAndMakeVisible(*row);

        mRows[static_cast<size_t>(size)] = std::move(row);
    }

    mCloseButton.setIcon(nn::icons::crossStroked, NnFlatButton::IconStyle::stroked, nn::metrics::cancelGlyphSize);
    mCloseButton.setCornerRadius(4.0f);
    mCloseButton.setTooltip("Close");
    mCloseButton.onClick = [this] {
        if (onCloseRequested != nullptr) {
            onCloseRequested();
        }
    };
    addAndMakeVisible(mCloseButton);

    mOpenFolderButton.setIcon(nn::icons::folderStroked, NnFlatButton::IconStyle::stroked, ICON_SIZE);
    mOpenFolderButton.setLabel("Open models folder", nn::fonts::buttonLabel());
    mOpenFolderButton.setPadding(10, 12, 7);
    mOpenFolderButton.setCornerRadius(static_cast<float>(nn::metrics::controlCorner));
    mOpenFolderButton.setColour(NnFlatButton::backgroundColourId, nn::colours::popupRowHover);
    mOpenFolderButton.setColour(NnFlatButton::outlineColourId, nn::colours::popupBorder);
    mOpenFolderButton.setColour(NnFlatButton::iconColourId, nn::colours::textIcon);
    mOpenFolderButton.setColour(NnFlatButton::textColourId, nn::colours::textButton);
    mOpenFolderButton.onClick = [] { NNFileUtils::openDirectory(NNFileUtils::getModelsDirectory()); };
    addAndMakeVisible(mOpenFolderButton);

    setTitle("Transcription model");

    mHasInstalledModel = NNFileUtils::isAnyModelInstalled();
    _updateRows();

    // Also while hidden: noticing the last checkpoint disappear is what brings the panel back.
    startTimerHz(POLL_HZ);

    mProcessor.getModelDownloader().addChangeListener(this);
}

ModelDownloadPanel::~ModelDownloadPanel()
{
    mProcessor.getModelDownloader().removeChangeListener(this);
}

int ModelDownloadPanel::getIdealWidth()
{
    return PANEL_WIDTH;
}

int ModelDownloadPanel::getIdealHeight()
{
    const int num_rows = static_cast<int>(ALL_MODEL_SIZES.size());

    return PAD_TOP + TITLE_HEIGHT + SUBTITLE_HEIGHT + HEADER_GAP + num_rows * ROW_HEIGHT + (num_rows - 1) * ROW_GAP
           + FOOTER_GAP + BUTTON_HEIGHT + PAD_BOTTOM;
}

void ModelDownloadPanel::setCloseButtonVisible(bool inVisible)
{
    mCloseButton.setVisible(inVisible);
}

void ModelDownloadPanel::visibilityChanged()
{
    if (isVisible()) {
        _refresh();
    }

    if (onVisibilityChanged != nullptr) {
        onVisibilityChanged();
    }
}

void ModelDownloadPanel::changeListenerCallback(juce::ChangeBroadcaster* inSource)
{
    juce::ignoreUnused(inSource);
    _refresh();
}

void ModelDownloadPanel::timerCallback()
{
    _refresh();
}

void ModelDownloadPanel::_refresh()
{
    const bool has_installed_model = NNFileUtils::isAnyModelInstalled();
    const bool installed_changed = has_installed_model != mHasInstalledModel;
    mHasInstalledModel = has_installed_model;

    const std::optional<ModelSize> in_use_before = mInUse;

    _updateRows();

    // The title follows whether anything is installed.
    if (installed_changed) {
        repaint();
    }

    if (installed_changed && onInstalledModelsChanged != nullptr) {
        onInstalledModelsChanged();
    }

    if (mInUse != in_use_before && onModelInUseChanged != nullptr) {
        onModelInUseChanged();
    }
}

juce::Component* ModelDownloadPanel::getInitialFocus()
{
    const auto in_use =
        std::find_if(mRows.begin(), mRows.end(), [](const auto& inRow) { return inRow->getToggleState(); });

    return in_use != mRows.end() ? in_use->get() : mRows.front().get();
}

void ModelDownloadPanel::_updateRows()
{
    mInUse = NNFileUtils::getInstalledModelSize(NnGlobalSettings::getModelSize());

    for (const auto& row: mRows) {
        row->update(mProcessor.getModelDownloader().getStatus(row->modelSize),
                    NNFileUtils::isModelInstalled(row->modelSize),
                    mInUse == row->modelSize);
    }
}

void ModelDownloadPanel::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop(PAD_TOP);

    mCloseButton.setBounds(area.withHeight(TITLE_HEIGHT)
                               .withTrimmedRight(CONTENT_X)
                               .removeFromRight(nn::metrics::cancelHitSize)
                               .withSizeKeepingCentre(nn::metrics::cancelHitSize, nn::metrics::cancelHitSize));

    area.removeFromTop(TITLE_HEIGHT + SUBTITLE_HEIGHT + HEADER_GAP);

    for (auto& row: mRows) {
        row->setBounds(area.removeFromTop(ROW_HEIGHT).reduced(ROW_INSET_X, 0));
        area.removeFromTop(ROW_GAP);
    }

    area.removeFromTop(FOOTER_GAP - ROW_GAP);

    const int folder_width = mOpenFolderButton.getIdealWidth();
    mOpenFolderButton.setBounds(area.removeFromTop(BUTTON_HEIGHT).withTrimmedLeft(CONTENT_X).withWidth(folder_width));
}

void ModelDownloadPanel::paint(juce::Graphics& g)
{
    const auto surface = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(nn::colours::popupBg);
    g.fillRoundedRectangle(surface, PANEL_CORNER);
    g.setColour(nn::colours::popupBorder);
    g.drawRoundedRectangle(surface, PANEL_CORNER, 1.0f);

    auto header = getLocalBounds().reduced(CONTENT_X, 0);
    header.removeFromTop(PAD_TOP);

    g.setColour(nn::colours::textPrimary);
    g.setFont(nn::fonts::filename());
    g.drawText(mHasInstalledModel ? "Transcription model" : "No transcription model installed",
               header.removeFromTop(TITLE_HEIGHT).withTrimmedRight(nn::metrics::cancelHitSize + CONTROL_GAP),
               juce::Justification::centredLeft,
               true);

    g.setColour(nn::colours::textLabel);
    g.setFont(nn::fonts::menuItem());
    g.drawText(mHasInstalledModel ? "Tick the model to transcribe with." : "Download a model to start transcribing.",
               header.removeFromTop(SUBTITLE_HEIGHT),
               juce::Justification::centredLeft,
               true);
}
