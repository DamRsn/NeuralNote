//
// A row of a list the user ticks or picks from.
//

#ifndef NnListRow_h
#define NnListRow_h

#include "NnButton.h"

/**
 * A row that Up, Down, Home and End move from, among the rows sharing its parent. The focused row
 * is scrolled into view.
 *
 * Its toggle state is the owner's to set: a click only calls onClick.
 */
class NnListRow : public NnButton
{
public:
    enum class Selection { multiple, single };

    NnListRow(const juce::String& inName, Selection inSelection);

    bool keyPressed(const juce::KeyPress& inKey) override;

    void focusGained(FocusChangeType inCause) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NnListRow)
};

#endif // NnListRow_h
