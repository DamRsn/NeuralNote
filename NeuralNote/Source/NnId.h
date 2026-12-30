//
// Created by Damien Ronssin on 13.07.2024.
//

#ifndef NNID_H
#define NNID_H

#include <JuceHeader.h>

namespace NnId
{
inline static Identifier ValueId = "value";

inline static Identifier IdId = "id";

inline static Identifier FullStateId = "NEURAL_NOTE_FULL_STATE";

inline static Identifier ParametersId = "PARAMETERS";

inline static Identifier NeuralNoteStateId = "NEURAL_NOTE_STATE";

inline static Identifier NeuralNoteVersionId = "NEURAL_NOTE_VERSION";

inline static Identifier SourceAudioNativeSrPathId = "SOURCE_AUDIO_NATIVE_SR_PATH";

inline static Identifier PlayheadPositionSecId = "PLAYHEAD_POSITION_SEC";

inline static Identifier PlayheadCenteredId = "PLAYHEAD_CENTERED";

inline static Identifier LoopEnabledId = "LOOP_ENABLED";

inline static Identifier MidiOut = "MIDI_OUT";

inline static Identifier ExportTempoId = "EXPORT_TEMPO";

// A MidiOverflowMode, for transcriptions with more melodic instruments than there are channels.
inline static Identifier MidiOverflowModeId = "MIDI_OVERFLOW_MODE";

// How much of the notes' estimated dynamics is played and exported, from 0, which gives every note
// FIXED_NOTE_AMPLITUDE, to 1.
inline static Identifier NoteDynamicsId = "NOTE_DYNAMICS";

inline static Identifier ZoomLevelId = "ZOOM_LEVEL";

// The piano roll's vertical zoom, as the slider's normalised position. Negative means the view has
// not been told what to show and picks the zoom that fits the transcription; moving the slider is
// what takes it off that, and Reset piano roll zoom is what puts it back.
inline static Identifier VerticalZoomId = "VERTICAL_ZOOM";

// --------------- Instrument mixer -----------------
// A child tree, one node per program, holding the per-instrument fader, mute and solo.
inline static Identifier InstrumentMixerId = "INSTRUMENT_MIXER";

inline static Identifier InstrumentId = "INSTRUMENT";

inline static Identifier ProgramId = "PROGRAM";

inline static Identifier GainDbId = "GAIN_DB";

inline static Identifier MutedId = "MUTED";

inline static Identifier SoloedId = "SOLOED";

// --------------- Instrument selection -------------
// Which instruments the next transcription should look for, as comma-separated msl group ids.
// Empty lets the model choose. A flat property rather than a child tree, so it rides along with
// every other property through save, restore and defaulting.
inline static Identifier SelectedInstrumentGroupsId = "SELECTED_INSTRUMENT_GROUPS";

// --------------- Transcription --------------------
// Children of the full state, not of NEURAL_NOTE_STATE, written only by getStateInformation and read
// only by setStateInformation. At most one of the two is present: the finished transcription, or
// a paused one, which has the same properties plus FINALIZED_THROUGH and RESUME_POINT.
inline static Identifier TranscriptionId = "TRANSCRIPTION";

inline static Identifier PartialTranscriptionId = "PARTIAL_TRANSCRIPTION";

inline static Identifier TranscriptionFormatVersionId = "FORMAT_VERSION";

// The checkpoint that produced the notes, as modelSizeToString writes it.
inline static Identifier TranscriptionModelSizeId = "MODEL_SIZE";

// The notes before post-processing, as a JSON array of [onset_sec, offset_sec, pitch, program], with
// times to the microsecond.
inline static Identifier TranscriptionNotesId = "NOTES";

// Their MIDI velocities, as a JSON array in the order of NOTES and before NOTE_DYNAMICS is applied.
// Only there when the notes do not all have FIXED_NOTE_AMPLITUDE, as those of a paused transcription do.
inline static Identifier TranscriptionVelocitiesId = "VELOCITIES";

// Seconds of audio the notes cover, from the start.
inline static Identifier FinalizedThroughId = "FINALIZED_THROUGH";

// The library's resume point, passed back to it unread.
inline static Identifier ResumePointId = "RESUME_POINT";

// The run's progress at the resume point, in [0, 1].
inline static Identifier ResumeProgressId = "RESUME_PROGRESS";

// To be set in this specific order
const std::vector<std::pair<Identifier, var>> OrderedStatePropertiesWithDefault = {
    {ExportTempoId, 120.0},
    {MidiOverflowModeId, 0}, // MidiOverflowMode::ReuseChannels
    {NoteDynamicsId, 1.0},
    {SourceAudioNativeSrPathId, String()},
    {PlayheadPositionSecId, 0.0},
    {PlayheadCenteredId, true},
    {LoopEnabledId, false},
    {ZoomLevelId, 1.0},
    {VerticalZoomId, -1.0},
    {SelectedInstrumentGroupsId, String()}};

} // namespace NnId

#endif //NNID_H
