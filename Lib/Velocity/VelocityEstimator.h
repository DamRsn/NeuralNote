#ifndef VelocityEstimator_h
#define VelocityEstimator_h

#include <span>
#include <vector>

#include "NoteEvent.h"

/**
 * Estimates how loud each transcribed note was played, from the audio it was transcribed from.
 *
 * The result is a relative dynamic within one instrument of one recording, not the velocity the
 * performer's instrument would have reported. See README.md in this folder for the method.
 */
namespace VelocityEstimator
{
/** What to do with drum hits: some transcription models already say how hard they were struck. */
enum class DrumHits { KeepAmplitude, Measure };

/**
 * @param inSamples The transcribed audio, one channel.
 * @param inSampleRate Its rate in Hz.
 * @param inNotes Every note of the transcription, in any order: how loud a note is depends on the
 *                other notes sounding with it and on the rest of its instrument's part.
 * @param inDrumHits Whether drum hits are measured or keep the amplitude they came with.
 * @return One amplitude per note, in inNotes' order, each a whole MIDI velocity from 1 to 127
 *         divided by 127. When it cannot be measured, a drum hit keeps the amplitude it came with
 *         and a pitched note gets that of its instrument's median.
 */
std::vector<double> estimate(std::span<const float> inSamples,
                             double inSampleRate,
                             const std::vector<NoteEvent>& inNotes,
                             DrumHits inDrumHits);
} // namespace VelocityEstimator

#endif // VelocityEstimator_h
