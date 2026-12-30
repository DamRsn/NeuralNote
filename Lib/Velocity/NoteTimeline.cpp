#include "NoteTimeline.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace
{
bool isUsable(const NoteEvent& inNote)
{
    return inNote.pitch >= 0 && inNote.pitch <= 127 && std::isfinite(inNote.startTime) && std::isfinite(inNote.endTime);
}
} // namespace

NoteTimeline::NoteTimeline(const std::vector<NoteEvent>& inNotes, Kind inKind)
    : mNotes(inNotes)
{
    for (size_t i = 0; i < mNotes.size(); ++i) {
        if (mNotes[i].isDrum() == (inKind == Kind::Drums) && isUsable(mNotes[i])) {
            mOrder.push_back(i);
        }
    }

    std::sort(mOrder.begin(), mOrder.end(), [this](size_t inA, size_t inB) {
        const auto& a = mNotes[inA];
        const auto& b = mNotes[inB];

        return std::tie(a.startTime, a.pitch, a.program, a.endTime, inA)
               < std::tie(b.startTime, b.pitch, b.program, b.endTime, inB);
    });
}

void NoteTimeline::visit(double inSecondsBefore, double inSecondsAfter, const Visitor& inVisitor) const
{
    std::vector<const NoteEvent*> neighbours;
    size_t next = 0;

    for (size_t index: mOrder) {
        const double onset = mNotes[index].startTime;

        while (next < mOrder.size() && mNotes[mOrder[next]].startTime <= onset + inSecondsAfter) {
            neighbours.push_back(&mNotes[mOrder[next]]);
            ++next;
        }

        std::erase_if(neighbours, [&](const NoteEvent* inNote) { return inNote->endTime < onset - inSecondsBefore; });

        inVisitor(index, neighbours);
    }
}
