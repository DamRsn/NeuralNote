//
// Created by Damien Ronssin on 07.08.26.
//

#include "NnToolbar.h"

#include "NeuralNoteTooltips.h"
#include "NNFileUtils.h"
#include "NnAccessibility.h"
#include "NnFonts.h"
#include "NnGlobalSettings.h"
#include "NnIcons.h"
#include "NnLogger.h"
#include "NnLook.h"
#include "PluginProcessor.h"

namespace
{
constexpr int PADDING_SIDE = 14;
constexpr int FILENAME_GAP = 12; // the least the filename keeps clear of the dynamics pill
constexpr int PILL_PADDING = 10;
constexpr int PILL_GAP = 8;
constexpr int TEMPO_VALUE_WIDTH = 40;
constexpr int DYNAMICS_SLIDER_WIDTH = 64;
constexpr int DYNAMICS_VALUE_WIDTH = 24;
constexpr int SPINNER_WIDTH = 7;
constexpr int SPINNER_HEIGHT = 4;
constexpr int SPINNER_GAP = 2;
constexpr float LABEL_TRACKING = 0.09f;
} // namespace

NnToolbar::NnToolbar(NeuralNoteAudioProcessor& inProcessor)
    : mProcessor(inProcessor)
    , mDragButton(&inProcessor)
{
    auto tempo_is_valid = [](const juce::String& inText) {
        if (inText.isEmpty()) {
            return false;
        }

        const float tempo = inText.getFloatValue();
        return tempo >= 20.0f && tempo <= 999.0f;
    };

    auto correct_tempo = [](const juce::String& inText) {
        return inText.isEmpty() ? juce::String("120")
                                : juce::String(juce::jlimit(20.0f, 999.0f, inText.getFloatValue()));
    };

    mTempoEditor = std::make_unique<NumericTextEditor<double>>(
        &mProcessor, NnId::ExportTempoId, 6, 120.0, juce::Justification::centredLeft, tempo_is_valid, correct_tempo);
    mTempoEditor->setTooltip(NeuralNoteTooltips::export_tempo);
    mTempoEditor->setTitle("Export tempo");

    // TextEditor only centres vertically when the line fits below its top indent, so the indent goes
    // and the editor takes the pill's full height.
    mTempoEditor->setIndents(mTempoEditor->getLeftIndent(), 0);
    addAndMakeVisible(*mTempoEditor);

    mDynamicsSlider.setRange(0.0, 1.0, 0.01);
    mDynamicsSlider.setDoubleClickReturnValue(true, 1.0);
    mDynamicsSlider.setTooltip(NeuralNoteTooltips::note_dynamics);
    mDynamicsSlider.onValueChange = [this] { repaint(mDynamicsPill); };
    // Follows the state both ways, so a restored session moves the slider too.
    mDynamicsSlider.getValueObject().referTo(
        mProcessor.getValueTree().getPropertyAsValue(NnId::NoteDynamicsId, nullptr));
    addAndMakeVisible(mDynamicsSlider);

    mExportButton.setIcon(nn::icons::folderStroked, NnFlatButton::IconStyle::stroked, 13.0f);
    mExportButton.setLabel("Export MIDI out", nn::fonts::buttonLabel());
    mExportButton.setPadding(12, 12, 7);
    mExportButton.setColour(NnFlatButton::backgroundColourId, nn::colours::bgControlAlt);
    mExportButton.setColour(NnFlatButton::iconColourId, nn::colours::textIconSoft);
    mExportButton.setColour(NnFlatButton::textColourId, nn::colours::textButton);
    mExportButton.setTooltip("Write the transcribed MIDI to a file");
    mExportButton.onClick = [this] { _exportMidiFile(); };
    addAndMakeVisible(mExportButton);

    addAndMakeVisible(mDragButton);

    mClearButton.setIcon(nn::icons::trashStroked, NnFlatButton::IconStyle::stroked, 13.0f);
    mClearButton.setColour(NnFlatButton::backgroundColourId, nn::colours::bgControlAlt);
    mClearButton.setColour(NnFlatButton::iconColourId, nn::colours::textIconSoft);
    mClearButton.setTooltip(NeuralNoteTooltips::clear);
    mClearButton.onClick = [this] { _clearOneStep(); };
    addAndMakeVisible(mClearButton);

    updateEnablements();
}

void NnToolbar::resized()
{
    auto bounds = getLocalBounds().withTrimmedBottom(1).reduced(PADDING_SIDE, 0);

    const int button_height = nn::metrics::toolbarButton;

    auto place_right = [&bounds](juce::Component& inComponent, int inWidth) {
        inComponent.setBounds(bounds.removeFromRight(inWidth).withSizeKeepingCentre(inWidth, button_height));
        bounds.removeFromRight(nn::metrics::controlGap);
    };

    place_right(mClearButton, button_height);
    place_right(mDragButton, mDragButton.getIdealWidth());
    place_right(mExportButton, mExportButton.getIdealWidth());

    const int label_width =
        juce::roundToInt(std::ceil(nn::trackedTextWidth("EXPORT TEMPO", nn::fonts::pillLabel(), LABEL_TRACKING)));
    const int tempo_width = 2 * PILL_PADDING + label_width + PILL_GAP + TEMPO_VALUE_WIDTH + PILL_GAP + SPINNER_WIDTH;

    mTempoPill = bounds.removeFromRight(tempo_width).withSizeKeepingCentre(tempo_width, button_height);
    mTempoEditor->setBounds(
        mTempoPill.getX() + PILL_PADDING + label_width + PILL_GAP, mTempoPill.getY(), TEMPO_VALUE_WIDTH, button_height);
    bounds.removeFromRight(nn::metrics::controlGap);

    const int dynamics_label_width =
        juce::roundToInt(std::ceil(nn::trackedTextWidth("DYNAMICS", nn::fonts::pillLabel(), LABEL_TRACKING)));
    const int dynamics_width =
        2 * PILL_PADDING + dynamics_label_width + 2 * PILL_GAP + DYNAMICS_SLIDER_WIDTH + DYNAMICS_VALUE_WIDTH;

    mDynamicsPill = bounds.removeFromRight(dynamics_width).withSizeKeepingCentre(dynamics_width, button_height);
    mDynamicsSlider.setBounds(mDynamicsPill.getX() + PILL_PADDING + dynamics_label_width + PILL_GAP,
                              mDynamicsPill.getY(),
                              DYNAMICS_SLIDER_WIDTH,
                              button_height);
}

void NnToolbar::paint(juce::Graphics& g)
{
    g.fillAll(nn::colours::bgRoot);
    nn::drawBottomBorder(g, getLocalBounds(), nn::colours::divSoft);

    _paintDynamicsPill(g);
    _paintTempoPill(g);

    auto filename_area = getLocalBounds()
                             .withTrimmedBottom(1)
                             .reduced(PADDING_SIDE, 0)
                             .withTrimmedRight(getWidth() - mDynamicsPill.getX() + FILENAME_GAP);

    // Nothing at all when there is no file: the waveform's drop zone right below already says the
    // window is empty, and a second sentence saying it is one too many.
    const juce::String filename = mProcessor.getSourceAudioManager()->getDroppedFilename();

    g.setColour(nn::colours::textFile);
    g.setFont(nn::fonts::filename());
    g.drawText(filename, filename_area, juce::Justification::centredLeft, true);
}

void NnToolbar::updateEnablements()
{
    const bool is_finished = mProcessor.getState() == PopulatedAudioAndMidiRegions;

    // Export and drag stay off mid-transcription: a half-finished file gives no sign that it is one.
    mExportButton.setEnabled(is_finished);
    mDragButton.setEnabled(is_finished);
    mTempoEditor->setEnabled(is_finished);
    mTempoEditor->setAlpha(is_finished ? 1.0f : nn::DISABLED_ALPHA);

    // Not while recording: clearing would stop the recording behind the record button's back.
    const State state = mProcessor.getState();
    mClearButton.setEnabled(state == LoadingAudio || state == AudioLoaded || state == Processing || state == Paused
                            || state == PopulatedAudioAndMidiRegions);

    resized();
    repaint();
}

void NnToolbar::_exportMidiFile()
{
    const juce::String filename =
        NNFileUtils::getMidiExportFileName(mProcessor.getSourceAudioManager()->getDroppedFilename());

    mFileChooser = std::make_shared<juce::FileChooser>(
        "Export MIDI", NnGlobalSettings::getMidiExportDirectory().getChildFile(filename), "*.mid");

    mFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [this](const juce::FileChooser& inChooser) {
            const juce::File file = inChooser.getResult();

            if (file == juce::File {}) {
                return;
            }

            const double export_bpm = mProcessor.getValueTree().getProperty(NnId::ExportTempoId, 120.0);
            const auto overflow_mode =
                static_cast<MidiOverflowMode>(static_cast<int>(mProcessor.getValueTree().getProperty(
                    NnId::MidiOverflowModeId, static_cast<int>(MidiOverflowMode::ReuseChannels))));

            const bool success =
                mMidiFileWriter.writeMidiFile(mProcessor.getTranscriptionManager()->getNoteEventVector(),
                                              file,
                                              export_bpm,
                                              mProcessor.getSourceAudioManager()->getExportStartOffsetSeconds(),
                                              overflow_mode);

            if (!success) {
                NnLogger::write(NnLogger::Level::Error, "NnToolbar: Could not write the MIDI file.");
                juce::NativeMessageBox::showMessageBoxAsync(
                    juce::MessageBoxIconType::NoIcon, "Error", "Could not write the MIDI file.");
                return;
            }

            NnGlobalSettings::setMidiExportDirectory(file.getParentDirectory());
            nn::accessibility::announceAfterDialog(*this, "MIDI exported: " + file.getFileName());
        });
}

void NnToolbar::_clearOneStep()
{
    switch (mProcessor.getState()) {
        case Processing:
            // A discarded run ends in clearTranscription(), so the audio stays for the next click.
            mProcessor.getTranscriptionManager()->discardTranscription();
            break;

        case Paused:
        case PopulatedAudioAndMidiRegions:
            mProcessor.clearTranscription();
            break;

        case LoadingAudio:
        case AudioLoaded:
            mProcessor.clear();
            break;

        // The button is disabled in both.
        case Recording:
        case EmptyAudioAndMidiRegions:
            break;
    }
}

void NnToolbar::_paintDynamicsPill(juce::Graphics& g) const
{
    g.setColour(nn::colours::bgControlAlt);
    g.fillRoundedRectangle(mDynamicsPill.toFloat(), static_cast<float>(nn::metrics::controlCorner));

    auto content = mDynamicsPill.reduced(PILL_PADDING, 0);

    g.setColour(nn::colours::textDim);
    nn::drawTrackedText(
        g, "DYNAMICS", nn::fonts::pillLabel(), content.toFloat(), juce::Justification::centredLeft, LABEL_TRACKING);

    g.setFont(nn::fonts::pillLabel());
    g.drawText(juce::String(mDynamicsSlider.getValue(), 2),
               content.removeFromRight(DYNAMICS_VALUE_WIDTH),
               juce::Justification::centredRight,
               false);
}

void NnToolbar::_paintTempoPill(juce::Graphics& g) const
{
    if (mTempoPill.isEmpty()) {
        return;
    }

    // Dimmed rather than absent before there is a transcription to export: the export group holds
    // its place in the toolbar either way, and an empty gap there reads as something failing to
    // draw.
    const float alpha = mTempoEditor->isEnabled() ? 1.0f : nn::DISABLED_ALPHA;

    g.setColour(nn::colours::bgControlAlt.withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(mTempoPill.toFloat(), static_cast<float>(nn::metrics::controlCorner));

    auto content = mTempoPill.reduced(PILL_PADDING, 0);

    g.setColour(nn::colours::textDim.withMultipliedAlpha(alpha));
    nn::drawTrackedText(
        g, "EXPORT TEMPO", nn::fonts::pillLabel(), content.toFloat(), juce::Justification::centredLeft, LABEL_TRACKING);

    // Stacked triangles rather than a spinner control: the value is typed, and these say the field
    // is a number without pretending to be a second way of setting it.
    auto spinner =
        content.removeFromRight(SPINNER_WIDTH).withSizeKeepingCentre(SPINNER_WIDTH, 2 * SPINNER_HEIGHT + SPINNER_GAP);

    g.fillPath(nn::icons::triangleUp(spinner.removeFromTop(SPINNER_HEIGHT).toFloat()));
    spinner.removeFromTop(SPINNER_GAP);
    g.fillPath(nn::icons::triangleDown(spinner.toFloat()));
}
