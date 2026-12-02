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

// msl::Note carries no velocity (the model only emits onset/offset/pitch), so amplitudes are
// estimated from the source audio (VelocityEstimator). This fixed value is the fallback for a
// note whose attack cannot be measured, and for notes saved before amplitudes were persisted.
static constexpr double FIXED_NOTE_AMPLITUDE = 100.0 / 127.0;

static constexpr int MIN_MIDI_NOTE = 0;
static constexpr int MAX_MIDI_NOTE = 127;

/** The three MuScriptor checkpoints. Nothing else can be loaded. */
enum class ModelSize { Small, Medium, Large };

static constexpr ModelSize DEFAULT_MODEL_SIZE = ModelSize::Medium;

static constexpr std::array<ModelSize, 3> ALL_MODEL_SIZES = {ModelSize::Small, ModelSize::Medium, ModelSize::Large};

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
