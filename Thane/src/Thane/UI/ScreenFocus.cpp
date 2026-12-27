#include "ScreenFocus.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "Screen.h"

namespace Thane {
    static float GetGap(float firstMin, float firstMax, float secondMin, float secondMax) {
        return std::max({ secondMin - firstMax, firstMin - secondMax, 0.0f });
    }

    // Between their edges, and then between their middles, because boxes beside each other can be equally close
    static std::pair<float, float> GetDistance(const AABB2D& first, const AABB2D& second) {
        const float gapX = GetGap(first.Min.X, first.Max.X, second.Min.X, second.Max.X);
        const float gapY = GetGap(first.Min.Y, first.Max.Y, second.Min.Y, second.Max.Y);
        const Vec2f middles = (second.Min + second.Max - first.Min - first.Max) * 0.5f;

        return { std::hypot(gapX, gapY), std::hypot(middles.X, middles.Y) };
    }

    bool ScreenFocus::CanHave(const Widget& widget) {
        return widget.CanFocus() && (widget.IsUsable() || (widget.CanFocusWhenOff && widget.m_Screen));
    }

    // What is inside of one that can have the focus belongs to it, such as the arrows of a Choice
    void ScreenFocus::ListIn(Widget& widget, bool isOn, std::vector<Widget*>& found) {
        const bool isSeen = widget.IsShown.Get() && widget.Opacity > 0.0f && widget.m_PlacedIn > 0;
        if (!isSeen)
            return;

        isOn &= widget.IsEnabled.Get();
        if (widget.CanFocus()) {
            if (isOn || widget.CanFocusWhenOff)
                found.push_back(&widget);
            return;
        }

        for (Widget* child : widget.GetShownChildren()) {
            if (child->m_PlacedIn == widget.m_PlacedIn)
                ListIn(*child, isOn, found);
        }
    }

    // As ListIn, but from the inside out, so a frame in which nothing changes needs no list
    bool ScreenFocus::IsListed(const Widget& widget) {
        if (!CanHave(widget))
            return false;

        for (const Widget* around = &widget; around; around = around->m_Parent) {
            const bool isSeen = around->IsShown.Get() && around->Opacity > 0.0f && around->m_PlacedIn == widget.m_PlacedIn && around->m_PlacedIn > 0;
            if (!isSeen || (around != &widget && around->CanFocus()))
                return false;
        }

        return true;
    }

    std::vector<Widget*> ScreenFocus::ListAll() const {
        std::vector<Widget*> all;
        ListIn(m_Screen, true, all);

        return all;
    }

    Widget* ScreenFocus::FindFirst(const std::vector<Widget*>& all) const {
        const auto wanted = std::find_if(all.begin(), all.end(), [](const Widget* widget) { return widget->StartsFocused; });
        return wanted != all.end() ? *wanted : all.front();
    }

    Widget* ScreenFocus::FindNearest(const std::vector<Widget*>& all) const {
        return *std::min_element(all.begin(), all.end(), [&](const Widget* first, const Widget* second) {
            return GetDistance(m_LastBox, first->m_Box) < GetDistance(m_LastBox, second->m_Box);
        });
    }

    // After each layout and before each key, because the one that had the focus can be gone, hidden or off by then
    void ScreenFocus::Refresh() {
        if (!m_Focused || !IsListed(*m_Focused)) {
            const std::vector<Widget*> all = ListAll();
            m_Focused = nullptr;
            if (!all.empty())
                m_Focused = m_HadOne ? FindNearest(all) : FindFirst(all);
        }

        if (m_Focused) {
            m_HadOne = true;
            m_LastBox = m_Focused->m_Box;
        }
    }

    // For the mouse too, so that keys go on from the one it points at
    void ScreenFocus::Remember(Widget& widget) {
        Widget* outermost = &widget;
        for (Widget* around = &widget; around; around = around->m_Parent) {
            if (around->CanFocus())
                outermost = around;
        }

        m_Focused = outermost;
        m_HadOne = true;
        m_LastBox = outermost->m_Box;
    }

    // There is only one highlight, so on all other screens nothing has it
    bool ScreenFocus::IsHighlighted(const Widget& widget) const {
        return s_IsByKeys ? m_IsActive && m_Focused == &widget : m_Screen.GetMouse().HasFocus(widget);
    }

    // Before it is deleted. Its place is kept, and the nearest to that comes next
    void ScreenFocus::Forget(const Widget& widget) {
        if (m_Focused == &widget)
            m_Focused = nullptr;
    }
}
