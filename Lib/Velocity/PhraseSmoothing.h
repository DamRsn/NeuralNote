#ifndef PhraseSmoothing_h
#define PhraseSmoothing_h

#include <vector>

/**
 * Steadies the measured levels of one instrument's notes. Pure maths, no audio.
 *
 * One note's level carries a few dB of measurement error, while dynamics mostly move by phrases: the
 * notes around it say something about how loud it was too.
 */
namespace PhraseSmoothing
{
struct NoteLevel {
    double onsetSeconds = 0.0;
    double levelDb = 0.0;
};

/**
 * Pulls each level part of the way towards the average level of the notes around it.
 * @param inNotes The measured notes of one instrument, in onset order.
 * @return One level in dB per note, in the same order.
 */
std::vector<double> smooth(const std::vector<NoteLevel>& inNotes);
} // namespace PhraseSmoothing

#endif // PhraseSmoothing_h
