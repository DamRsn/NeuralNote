//
// Created by Damien Ronssin on 03.08.26.
//

#ifndef TranscriptionConstants_h
#define TranscriptionConstants_h

#include <array>
#include <optional>
#include <string_view>

// Must match msl::Transcriber::SAMPLE_RATE (static_assert in MuscriptorEngine.cpp).
// Double, not int: most uses divide a sample count by it to get seconds.
static constexpr double TRANSCRIPTION_SAMPLE_RATE = 16000.0;

// The amplitude of a note whose loudness is not known: MuScriptor's until the transcription is
// finished and VelocityEstimator has measured them, as the model only emits onset, offset and pitch.
// Also what every note has with the note dynamics setting off. The reference implementation writes
// the same velocity.
static constexpr double FIXED_NOTE_AMPLITUDE = 100.0 / 127.0;

static constexpr int MIN_MIDI_NOTE = 0;
static constexpr int MAX_MIDI_NOTE = 127;

/**
 * The checkpoints that can be loaded, in the order the model panel lists them: MuScriptor's three
 * sizes, and dettato's one, which is another model behind the same picker rather than a size of anything.
 */
enum class ModelSize { Small, Medium, Large, Dettato };

static constexpr ModelSize DEFAULT_MODEL_SIZE = ModelSize::Medium;

static constexpr std::array<ModelSize, 4> ALL_MODEL_SIZES = {
    ModelSize::Small, ModelSize::Medium, ModelSize::Large, ModelSize::Dettato};

/** The name the converter gives this size, and what global.settings stores. */
inline const char* modelSizeToString(ModelSize inModelSize)
{
    switch (inModelSize) {
        case ModelSize::Small:
            return "small";
        case ModelSize::Medium:
            return "medium";
        case ModelSize::Large:
            return "large";
        case ModelSize::Dettato:
            return "dettato";
    }

    return "medium";
}

/** What the UI calls this size. */
inline const char* modelSizeToDisplayName(ModelSize inModelSize)
{
    switch (inModelSize) {
        case ModelSize::Small:
            return "Small";
        case ModelSize::Medium:
            return "Medium";
        case ModelSize::Large:
            return "Large";
        case ModelSize::Dettato:
            return "Dettato";
    }

    return "Medium";
}

/** @return Nothing for anything modelSizeToString did not write, including an empty string. */
inline std::optional<ModelSize> modelSizeFromString(std::string_view inName)
{
    for (const ModelSize size: ALL_MODEL_SIZES) {
        if (inName == modelSizeToString(size)) {
            return size;
        }
    }

    return std::nullopt;
}

inline ModelSize modelSizeFromString(std::string_view inName, ModelSize inFallback)
{
    return modelSizeFromString(inName).value_or(inFallback);
}

#endif // TranscriptionConstants_h
