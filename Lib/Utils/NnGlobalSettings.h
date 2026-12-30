//
// Created by Damien Ronssin on 29.08.26.
//

#ifndef NnGlobalSettings_h
#define NnGlobalSettings_h

#include <string>

#include <juce_core/juce_core.h>

#include "NnLogger.h"
#include "TranscriptionConstants.h"

/**
 * A compute device as the user picked it, by name rather than by index: indices move when drivers
 * or hardware change. Identical devices share a name, so ordinal counts among those.
 */
struct ComputeDeviceChoice {
    // Empty is Auto.
    std::string name;
    int ordinal = 0;

    bool isAuto() const { return name.empty(); }
    bool operator==(const ComputeDeviceChoice&) const = default;
};

/**
 * The settings that belong to the machine rather than to one plugin instance, kept in
 * <NeuralNote>/global.settings.
 *
 * Getters serve an in-memory copy, refreshed by reload(). Any setter saves every setting, not just
 * the one it changed, so the file lists what the app is using rather than only what the user has
 * touched. That assumes one instance is open at a time.
 *
 * Message thread only -- juce::PropertiesFile is not thread-safe.
 */
namespace NnGlobalSettings
{

/** Re-reads the file. Called when an editor opens, so a new window picks up outside changes. */
void reload();

ModelSize getModelSize();
void setModelSize(ModelSize inModelSize);

/** The scale an editor last applied, already clamped to the display it was on. */
double getEditorScale();
void setEditorScale(double inScale);

bool getTooltipsVisible();
void setTooltipsVisible(bool inVisible);

/** Whether a lit key is split into its instruments' colours, rather than all being of one colour.
    On by default. */
bool getKeysLitPerInstrument();
void setKeysLitPerInstrument(bool inPerInstrument);

ComputeDeviceChoice getComputeDevice();
void setComputeDevice(const ComputeDeviceChoice& inChoice);

/** Whether CrashReporter is on. Off by default: its handlers are the whole host process's. */
bool getCrashReportsEnabled();
void setCrashReportsEnabled(bool inEnabled);

/** Info by default. Saving does not apply it: see NnLogger::setLevel. */
NnLogger::Level getLogLevel();
void setLogLevel(NnLogger::Level inLevel);

/** Where the audio file chooser last picked a file. Empty if unset or gone, which leaves the
    starting folder to the OS. */
juce::File getAudioLoadDirectory();
void setAudioLoadDirectory(const juce::File& inDirectory);

/** Where a MIDI file was last exported, or the default export directory if unset or gone. */
juce::File getMidiExportDirectory();
void setMidiExportDirectory(const juce::File& inDirectory);

} // namespace NnGlobalSettings

#endif // NnGlobalSettings_h
