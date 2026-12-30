#ifndef NoteTimeline_h
#define NoteTimeline_h

#include <functional>
#include <span>
#include <vector>

#include "NoteEvent.h"

/**
 * Walks the pitched notes or the drum hits of a transcription in onset order, giving each one the
 * others of its kind around it.
 *
 * The neighbours are kept in a list that slides along with the walk, so the cost follows the
 * polyphony rather than the length of the song. Notes of the other kind, and those whose times or
 * pitch make no sense, are left out altogether.
 */
class NoteTimeline
{
public:
    enum class Kind { Pitched, Drums };

    /**
     * @param inNotes Borrowed, in any order. Must outlive this object.
     * @param inKind Which of them to walk.
     */
    NoteTimeline(const std::vector<NoteEvent>& inNotes, Kind inKind);

    /**
     * inNoteIndex is the note's position in the constructor's inNotes. inNeighbours are the notes
     * sounding at some point of the span around its onset, the note itself included.
     */
    using Visitor = std::function<void(size_t inNoteIndex, std::span<const NoteEvent* const> inNeighbours)>;

    /**
     * Visits every note of the chosen kind once, in onset order.
     * @param inSecondsBefore How far before an onset its neighbours are looked for.
     * @param inSecondsAfter How far after it.
     * @param inVisitor Called once per note.
     */
    void visit(double inSecondsBefore, double inSecondsAfter, const Visitor& inVisitor) const;

private:
    const std::vector<NoteEvent>& mNotes;

    /** Indices into mNotes, by onset, with ties broken on the notes' contents. */
    std::vector<size_t> mOrder;
};

#endif // NoteTimeline_h
