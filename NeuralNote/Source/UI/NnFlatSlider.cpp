//
// Created by Damien Ronssin on 07.08.26.
//

#include "NnFlatSlider.h"

#include "NnAccessibility.h"
#include "NnLook.h"

namespace
{
class SliderValue : public juce::AccessibilityValueInterface
{
public:
    explicit SliderValue(juce::Slider& inSlider)
        : mSlider(inSlider)
    {
    }

    bool isReadOnly() const override { return false; }

    double getCurrentValue() const override { return mSlider.getValue(); }

    juce::String getCurrentValueAsString() const override { return mSlider.getTextFromValue(mSlider.getValue()); }

    void setValue(double inValue) override
    {
        const juce::Slider::ScopedDragNotification drag(mSlider);
        mSlider.setValue(inValue, juce::sendNotificationSync);
    }

    void setValueAsString(const juce::String& inValue) override { setValue(mSlider.getValueFromText(inValue)); }

    AccessibleValueRange getRange() const override
    {
        const double interval = mSlider.getInterval();

        return {{mSlider.getMinimum(), mSlider.getMaximum()},
                interval > 0.0 ? interval : mSlider.getRange().getLength() / 100.0};
    }

private:
    juce::Slider& mSlider;
};

/** JUCE's own handler, which cannot be subclassed, hides sliders that are scrolled out of view. */
class SliderHandler : public juce::AccessibilityHandler
{
public:
    explicit SliderHandler(juce::Slider& inSlider)
        : juce::AccessibilityHandler(
              inSlider, juce::AccessibilityRole::slider, {}, Interfaces {std::make_unique<SliderValue>(inSlider)})
        , mSlider(inSlider)
    {
    }

    juce::AccessibleState getCurrentState() const override
    {
        return nn::accessibility::withOffscreenAccess(juce::AccessibilityHandler::getCurrentState(), mSlider);
    }

    juce::String getHelp() const override { return mSlider.getTooltip(); }

private:
    juce::Slider& mSlider;
};
} // namespace

int NnFlatSlider::ThumbLayout::getSliderThumbRadius(juce::Slider&)
{
    return THUMB_INDENT;
}

NnFlatSlider::NnFlatSlider(const juce::String& inTitle)
    : juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::NoTextBox)
{
    setLookAndFeel(&mThumbLayout.get());

    setColour(trackColourId, nn::colours::faderTrack);
    setColour(fillColourId, nn::colours::accent);
    setColour(thumbColourId, nn::colours::faderThumb);

    setMouseCursor(juce::MouseCursor::PointingHandCursor);

    setTitle(inTitle);
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
}

NnFlatSlider::~NnFlatSlider()
{
    // Before ~Slider, which would otherwise outlive the look and feel it still points at.
    setLookAndFeel(nullptr);
}

bool NnFlatSlider::keyPressed(const juce::KeyPress& inKey)
{
    const double step = mKeyStep > 0.0 ? mKeyStep : (getMaximum() - getMinimum()) / 100.0;
    double value = getValue();

    if (inKey == juce::KeyPress::rightKey || inKey == juce::KeyPress::upKey) {
        value += step;
    } else if (inKey == juce::KeyPress::leftKey || inKey == juce::KeyPress::downKey) {
        value -= step;
    } else if (inKey == juce::KeyPress::pageUpKey) {
        value += 10.0 * step;
    } else if (inKey == juce::KeyPress::pageDownKey) {
        value -= 10.0 * step;
    } else if (inKey == juce::KeyPress::homeKey) {
        value = getMinimum();
    } else if (inKey == juce::KeyPress::endKey) {
        value = getMaximum();
    } else {
        return juce::Slider::keyPressed(inKey);
    }

    // A gesture, so that a host records it as automation like a drag.
    const ScopedDragNotification drag(*this);
    setValue(value, juce::sendNotificationSync);

    return true;
}

void NnFlatSlider::focusGained(FocusChangeType)
{
    nn::accessibility::scrollIntoView(*this);
    repaint();
}

void NnFlatSlider::focusLost(FocusChangeType)
{
    repaint();
}

void NnFlatSlider::enablementChanged()
{
    juce::Slider::enablementChanged();

    if (!isEnabled() && hasKeyboardFocus(false)) {
        nn::accessibility::handOffFocus(*this);
    }
}

std::unique_ptr<juce::AccessibilityHandler> NnFlatSlider::createAccessibilityHandler()
{
    return std::make_unique<SliderHandler>(*this);
}

void NnFlatSlider::paintOverChildren(juce::Graphics& g)
{
    nn::drawFocusRing(g, *this, THUMB_WIDTH);
}

void NnFlatSlider::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float alpha = isEnabled() ? 1.0f : nn::DISABLED_ALPHA;

    // The same travel juce::Slider maps the drag across, so the thumb sits under the cursor.
    const float indent = static_cast<float>(THUMB_INDENT);
    const float travel = juce::jmax(1.0f, bounds.getWidth() - 2.0f * indent);
    const float proportion = static_cast<float>(valueToProportionOfLength(getValue()));
    const float thumb_centre = bounds.getX() + indent + proportion * travel;

    const auto track = juce::Rectangle<float>(bounds.getX(), 0.0f, bounds.getWidth(), TRACK_HEIGHT)
                           .withCentre({bounds.getCentreX(), bounds.getCentreY()});

    g.setColour(findColour(trackColourId).withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(track, TRACK_HEIGHT / 2.0f);

    const float fill_width = thumb_centre - track.getX();

    if (fill_width > 0.0f) {
        g.setColour(findColour(fillColourId).withMultipliedAlpha(alpha));
        g.fillRoundedRectangle(track.withWidth(fill_width), TRACK_HEIGHT / 2.0f);
    }

    g.setColour(findColour(thumbColourId).withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(
        juce::Rectangle<float>(THUMB_WIDTH, THUMB_HEIGHT).withCentre({thumb_centre, bounds.getCentreY()}),
        THUMB_WIDTH / 2.0f);
}
