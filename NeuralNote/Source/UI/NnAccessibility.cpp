//
// Keyboard focus and screen reader helpers.
//

#include "NnAccessibility.h"

#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <uiautomation.h>

namespace juce
{
// Defined in juce_Accessibility_windows.cpp, but not declared in a public header.
void sendAccessibilityPropertyChangedEvent(const AccessibilityHandler&, PROPERTYID, VARIANT);
} // namespace juce

namespace
{
// Looked up at run time: it only exists from Windows 10 1709 on, and the SDK declares it and its
// enums only for that target.
using RaiseNotificationEventFn = HRESULT(WINAPI*)(IRawElementProviderSimple*, int, int, BSTR, BSTR);

constexpr int NOTIFICATION_KIND_OTHER = 4;
constexpr int NOTIFICATION_PROCESSING_MOST_RECENT = 3;

RaiseNotificationEventFn getRaiseNotificationEvent()
{
    static const RaiseNotificationEventFn function = []() -> RaiseNotificationEventFn {
        HMODULE module = LoadLibraryW(L"UIAutomationCore.dll");

        if (module == nullptr) {
            return nullptr;
        }

        return reinterpret_cast<RaiseNotificationEventFn>(GetProcAddress(module, "UiaRaiseNotificationEvent"));
    }();

    return function;
}

// JUCE's postAnnouncement speaks through a SAPI voice of its own on Windows, not the screen reader.
void raiseNotification(const juce::AccessibilityHandler& inHandler, const juce::String& inMessage)
{
    const RaiseNotificationEventFn raise_notification_event = getRaiseNotificationEvent();
    auto* native = inHandler.getNativeImplementation();

    if (raise_notification_event == nullptr || native == nullptr) {
        return;
    }

    // JUCE's native element inherits from IRawElementProviderSimple first, so the object starts with
    // that interface; QueryInterface then hands back the properly adjusted pointer.
    auto* unknown = reinterpret_cast<IUnknown*>(native);
    IRawElementProviderSimple* provider = nullptr;

    if (FAILED(unknown->QueryInterface(__uuidof(IRawElementProviderSimple), reinterpret_cast<void**>(&provider)))
        || provider == nullptr) {
        return;
    }

    BSTR message = SysAllocString(inMessage.toWideCharPointer());
    BSTR activity_id = SysAllocString(L"NeuralNote");

    raise_notification_event(
        provider, NOTIFICATION_KIND_OTHER, NOTIFICATION_PROCESSING_MOST_RECENT, message, activity_id);

    SysFreeString(message);
    SysFreeString(activity_id);
    provider->Release();
}
} // namespace
#endif

void nn::accessibility::announce(juce::Component& inSource, const juce::String& inMessage)
{
#if JUCE_WINDOWS
    // From the window, as inSource may be hidden.
    if (auto* handler = inSource.getTopLevelComponent()->getAccessibilityHandler()) {
        raiseNotification(*handler, inMessage);
    }
#else
    juce::ignoreUnused(inSource);
    juce::AccessibilityHandler::postAnnouncement(inMessage, juce::AccessibilityHandler::AnnouncementPriority::medium);
#endif
}

void nn::accessibility::announceAfterDialog(juce::Component& inSource, const juce::String& inMessage)
{
    juce::Timer::callAfterDelay(500, [source = juce::Component::SafePointer<juce::Component>(&inSource), inMessage] {
        if (source != nullptr) {
            announce(*source, inMessage);
        }
    });
}

void nn::accessibility::notifyToggleStateChanged(juce::Button& inButton)
{
#if JUCE_WINDOWS
    auto* handler = inButton.getAccessibilityHandler();

    if (handler == nullptr) {
        return;
    }

    if (handler->getRole() == juce::AccessibilityRole::radioButton) {
        if (inButton.getToggleState()) {
            handler->notifyAccessibilityEvent(juce::AccessibilityEvent::rowSelectionChanged);
        }

        return;
    }

    // JUCE only reports the new state when the screen reader itself did the toggling.
    VARIANT new_value;
    VariantInit(&new_value);
    new_value.vt = VT_I4;
    new_value.lVal = inButton.getToggleState() ? ToggleState_On : ToggleState_Off;

    juce::sendAccessibilityPropertyChangedEvent(*handler, UIA_ToggleToggleStatePropertyId, new_value);
#else
    // juce::Button reports it.
    juce::ignoreUnused(inButton);
#endif
}

bool nn::accessibility::isNavigatingByKeyboard()
{
    const auto* focused = juce::Component::getCurrentlyFocusedComponent();

    return focused != nullptr && !focused->getMouseClickGrabsKeyboardFocus();
}

void nn::accessibility::focusFromClick(juce::Component* inTarget)
{
    for (auto* component = inTarget; component != nullptr; component = component->getParentComponent()) {
        if (component->getWantsKeyboardFocus() && component->getMouseClickGrabsKeyboardFocus() && component->isEnabled()
            && component->isShowing()) {
            component->grabKeyboardFocus();
            return;
        }
    }
}

void nn::accessibility::handOffFocus(juce::Component& inComponent)
{
    for (auto* parent = inComponent.getParentComponent(); parent != nullptr; parent = parent->getParentComponent()) {
        if (auto traverser = parent->createKeyboardFocusTraverser()) {
            if (auto* target = traverser->getDefaultComponent(parent)) {
                target->grabKeyboardFocus();
                return;
            }
        }
    }
}

void nn::accessibility::scrollIntoView(juce::Component& inComponent)
{
    auto* viewport = inComponent.findParentComponentOfClass<juce::Viewport>();

    if (viewport == nullptr) {
        return;
    }

    const auto* content = viewport->getViewedComponent();

    if (content == nullptr || !content->isParentOf(&inComponent)) {
        return;
    }

    const auto* item = &inComponent;

    while (item->getParentComponent() != content) {
        item = item->getParentComponent();
    }

    const auto view = viewport->getViewArea();
    const int lowest = item->getY();
    const int highest = std::min(item->getBottom() - view.getHeight(), lowest);

    viewport->setViewPosition(view.getX(), juce::jlimit(highest, lowest, view.getY()));
}

juce::AccessibleState nn::accessibility::withOffscreenAccess(juce::AccessibleState inState,
                                                             const juce::Component& inComponent)
{
    return inComponent.findParentComponentOfClass<juce::Viewport>() != nullptr ? inState.withAccessibleOffscreen()
                                                                               : inState;
}
