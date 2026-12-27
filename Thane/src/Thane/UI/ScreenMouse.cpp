#include "ScreenMouse.h"

#include <algorithm>
#include <utility>

#include "Screen.h"

namespace Thane {
    // From the front to the first one that takes the mouse, and then those around that one. True if there is one
    bool ScreenMouse::AddUnder(Widget& widget, const Vec2f& place, std::vector<Widget*>& under) {
        const bool isSeen = widget.IsShown.Get() && widget.Opacity > 0.0f && widget.m_PlacedIn > 0;
        if (!isSeen)
            return false;

        const std::vector<Widget*> children = widget.GetShownChildren();
        const bool isTakenInside = std::any_of(children.rbegin(), children.rend(), [&](Widget* child) {
            return child->m_PlacedIn == widget.m_PlacedIn && AddUnder(*child, place, under);
        });
        if (!isTakenInside && !widget.m_Box.Contains(place))
            return false;

        under.push_back(&widget);
        return isTakenInside || widget.CanFocus() || widget.KeepsMouse();
    }

    // What the game has just turned off counts at once, also before its look has changed
    bool ScreenMouse::IsUsable(const Widget& widget) {
        for (const Widget* around = &widget; around; around = around->m_Parent) {
            if (!around->m_Screen || !around->IsShown.Get() || !around->IsEnabled.Get())
                return false;
        }

        return true;
    }

    bool ScreenMouse::IsUnderMouse(const Widget& widget) const {
        return std::find(m_Under.begin(), m_Under.end(), &widget) != m_Under.end();
    }

    // Used with the mouse, the one it points at has the focus. A press keeps it
    void ScreenMouse::UpdateFocus() {
        const auto found = std::find_if(m_Under.begin(), m_Under.end(), [](const Widget* widget) { return widget->CanFocus(); });

        m_Focused = found != m_Under.end() && IsUsable(**found) ? *found : nullptr;
        if (m_Pressed)
            m_Focused = m_Pressed;
    }

    // True if this screen takes the mouse, so that nothing below it does
    bool ScreenMouse::MoveTo(const std::optional<Vec2f>& place, bool isCovered) {
        m_Under.clear();
        m_IsTaken = place && !isCovered && AddUnder(m_Screen, *place, m_Under);
        UpdateFocus();

        return m_IsTaken;
    }

    // True if it is taken. What is off takes a press too, or it would reach what is behind
    bool ScreenMouse::Press(MouseCode button) {
        if (button != MouseCode::ButtonLeft)
            return false;

        const auto found = std::find_if(m_Under.begin(), m_Under.end(), [](const Widget* widget) { return widget->CanFocus(); });
        if (found == m_Under.end())
            return m_IsTaken;

        if (IsUsable(**found))
            m_Pressed = *found;
        UpdateFocus();

        return true;
    }

    // A click is one only if the mouse is still over the widget
    void ScreenMouse::Release(MouseCode button) {
        if (button != MouseCode::ButtonLeft || !m_Pressed)
            return;

        Widget& widget = *std::exchange(m_Pressed, nullptr);
        if (IsUnderMouse(widget) && IsUsable(widget))
            widget.OnPress();

        UpdateFocus();
    }

    // Before it is deleted
    void ScreenMouse::Forget(const Widget& widget) {
        std::erase(m_Under, &widget);
        if (m_Pressed == &widget)
            m_Pressed = nullptr;
        if (m_Focused == &widget)
            m_Focused = nullptr;
    }
}
