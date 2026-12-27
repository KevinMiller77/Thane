#include "ScreenMouse.h"

#include <algorithm>
#include <utility>

#include "HeldKey.h"
#include "Highlight.h"
#include "Screen.h"
#include "ScrollArea.h"

namespace Thane {
    // From the front to the first one that takes the mouse, and then those around that one. True if there is one
    bool ScreenMouse::AddUnder(Widget& widget, const Vec2f& place, std::vector<Widget*>& under) {
        if (!widget.IsSeen())
            return false;

        const std::vector<Widget*> children = widget.GetSeenChildren();
        const bool isTakenInside = std::any_of(children.rbegin(), children.rend(), [&](Widget* child) {
            const AABB2D* cut = widget.FindCut(*child);
            return (!cut || cut->Contains(place)) && AddUnder(*child, place, under);
        });
        if (!isTakenInside && !widget.m_Box.Contains(place))
            return false;

        under.push_back(&widget);
        return isTakenInside || widget.CanPress() || widget.KeepsMouse();
    }

    bool ScreenMouse::IsUnderMouse(const Widget& widget) const {
        return std::find(m_Under.begin(), m_Under.end(), &widget) != m_Under.end();
    }

    bool ScreenMouse::IsInOrSame(const Widget& widget, const Widget& around) {
        const Widget* found = &widget;
        while (found && found != &around)
            found = found->m_Parent;

        return found != nullptr;
    }

    // Whoever took a press keeps the mouse until it is let go, and so does all that is in it and around it
    void ScreenMouse::LeaveOutOthers(std::vector<Widget*>& under) const {
        if (m_Pressed.empty())
            return;

        const Widget& pressed = *m_Pressed.begin()->second.Pressed;
        std::erase_if(under, [&](const Widget* widget) { return !IsInOrSame(*widget, pressed) && !IsInOrSame(pressed, *widget); });
    }

    // Where the mouse would be if it had gone along with the screen since the press, because that may still open
    Vec2f ScreenMouse::FindMovedOn(const PressedWidget& press, const Vec2f& place) const {
        return place + m_Screen.GetOpeningNow().Offset - press.OpeningOffset;
    }

    // A button that moved on under a mouse that stands still is still pressed
    void ScreenMouse::AddMovedOn(const Vec2f& place) {
        if (m_Pressed.empty() || IsUnderMouse(*m_Pressed.begin()->second.Pressed))
            return;

        const PressedWidget& press = m_Pressed.begin()->second;
        std::vector<Widget*> under;
        const bool isTaken = AddUnder(m_Screen, FindMovedOn(press, place), under);
        if (std::find(under.begin(), under.end(), press.Pressed) == under.end())
            return;

        m_Under = under;
        m_IsTaken |= isTaken;
    }

    // Each of these functions may remove others, or close the screen. What is removed is only deleted later
    void ScreenMouse::TellHovered(const std::vector<Widget*>& before) {
        const std::vector<Widget*> now = m_Under;
        const auto tell = [](const std::vector<Widget*>& widgets, const std::vector<Widget*>& others, bool isHovered) {
            for (Widget* widget : widgets) {
                const bool isChanged = std::find(others.begin(), others.end(), widget) == others.end();
                if (isChanged && widget->m_Screen)
                    widget->OnHover(isHovered);
            }
        };

        tell(before, now, false);
        tell(now, before, true);
    }

    void ScreenMouse::EndDrag(const PressedWidget& press) {
        if (press.IsDragged && press.Pressed->m_Screen)
            press.Pressed->OnDragEnd();
    }

    void ScreenMouse::MoveDragged(const std::optional<Vec2f>& place) {
        const std::map<MouseCode, PressedWidget> pressed = m_Pressed;
        for (const auto& [button, press] : pressed) {
            if (!press.IsDragged || !m_Pressed.contains(button))
                continue;

            if (!press.Pressed->IsUsable()) {
                m_Pressed.erase(button);
                EndDrag(press);
            } else if (place) {
                press.Pressed->OnDrag(FindMovedOn(press, *place));
            }
        }
    }

    // A press keeps it. After keys were used, only a mouse that really moves takes the highlight back, and only that is heard, not a screen that changes under it
    void ScreenMouse::UpdatePointed() {
        const auto pressed = m_Pressed.find(MouseCode::ButtonLeft);
        const auto found = std::find_if(m_Under.begin(), m_Under.end(), [](const Widget* widget) { return widget->CanFocus(); });

        Widget* now = found != m_Under.end() && ScreenFocus::CanHave(**found) ? *found : nullptr;
        if (pressed != m_Pressed.end())
            now = pressed->second.Pressed->CanFocus() ? pressed->second.Pressed : nullptr;

        ScreenFocus& focus = m_Screen.GetFocus();
        Widget* outermost = now ? &ScreenFocus::FindOutermost(*now) : nullptr;
        const bool wasHighlighted = outermost && focus.IsHighlighted(*outermost);
        m_Pointed = now;
        if (now && (s_HasMoved || pressed != m_Pressed.end()))
            Highlight::Use(HighlightedBy::Mouse);
        if (Highlight::IsByKeys())
            return;

        const Widget* before = Highlight::Get();
        if (!now && before && before->m_Screen == &m_Screen)
            Highlight::MoveTo(nullptr);
        if (!now)
            return;

        focus.Remember(*outermost);
        if (s_HasMoved && !wasHighlighted)
            outermost->PlaySoundOf(&Look::Focused);
    }

    // A press that no widget holds, such as one on a button that is off, leaves hovered what was, but nothing new lights up
    void ScreenMouse::LeaveOutNew(const std::vector<Widget*>& before) {
        std::erase_if(m_Under, [&](Widget* widget) { return std::find(before.begin(), before.end(), widget) == before.end(); });
        m_IsTaken = std::any_of(m_Under.begin(), m_Under.end(), [](const Widget* widget) { return widget->CanPress() || widget->KeepsMouse(); });
    }

    // True if this screen takes the mouse, so that nothing below it does
    bool ScreenMouse::MoveTo(const std::optional<Vec2f>& place, bool isCovered, MouseHeldBy heldBy) {
        const std::vector<Widget*> before = std::exchange(m_Under, {});
        m_Place = place;

        m_IsTaken = place && !isCovered && AddUnder(m_Screen, *place, m_Under);
        if (place && !isCovered)
            AddMovedOn(*place);
        LeaveOutOthers(m_Under);
        if (heldBy == MouseHeldBy::Others)
            LeaveOutNew(before);

        const bool isTaken = m_IsTaken;
        TellHovered(before);
        MoveDragged(place);
        UpdatePointed();

        return isTaken;
    }

    // True if it is taken. What is off takes a press too, or it would reach what is behind. A key that still changes a slider ends first, because only one of them can hold it. A drag may tell the game something that ends the press, so it counts as one from the start
    bool ScreenMouse::Press(MouseCode button) {
        const bool isLeft = button == MouseCode::ButtonLeft;
        if (isLeft)
            HeldKey::EndUse();

        const auto found = std::find_if(m_Under.begin(), m_Under.end(), [&](const Widget* widget) { return isLeft ? widget->CanPress() : (bool)widget->OnOtherClick; });
        if (found == m_Under.end())
            return isLeft && m_IsTaken;

        Widget& widget = **found;
        const bool isUsable = widget.IsUsable();
        if (isLeft)
            widget.PlaySoundOf(isUsable ? &Look::Pressed : &Look::Disabled);
        if (!isUsable)
            return true;

        m_Pressed[button] = { &widget, isLeft, m_Screen.GetOpeningNow().Offset };
        const bool isDragged = isLeft && widget.OnDrag(*m_Place);
        if (auto press = m_Pressed.find(button); press != m_Pressed.end())
            press->second.IsDragged = isDragged;
        UpdatePointed();

        return true;
    }

    // A click is one only if the mouse is still over the widget
    void ScreenMouse::Release(MouseCode button) {
        const auto found = m_Pressed.find(button);
        if (found == m_Pressed.end())
            return;

        const PressedWidget press = found->second;
        m_Pressed.erase(found);

        Widget& widget = *press.Pressed;
        const bool isClick = !press.IsDragged && IsUnderMouse(widget) && widget.IsUsable();
        if (isClick && button == MouseCode::ButtonLeft)
            widget.OnPress();
        else if (isClick)
            widget.OnOtherClick(button);

        EndDrag(press);
        UpdatePointed();
    }

    void ScreenMouse::CancelPresses() {
        for (const auto& [button, press] : std::exchange(m_Pressed, {}))
            EndDrag(press);

        UpdatePointed();
    }

    // One inside another goes to its end first, and then the outer one moves. At their ends they still take it, or the game behind would zoom
    bool ScreenMouse::TurnWheel(const Vec2f& wheel) {
        bool isOverArea = false;
        for (Widget* widget : m_Under) {
            ScrollArea* area = dynamic_cast<ScrollArea*>(widget);
            if (area && area->ScrollByWheel(wheel))
                return true;

            isOverArea |= area != nullptr;
        }

        return isOverArea || m_IsTaken;
    }

    bool ScreenMouse::IsPressed(const Widget& widget) const {
        const auto press = m_Pressed.find(MouseCode::ButtonLeft);
        return press != m_Pressed.end() && press->second.Pressed == &widget && (press->second.IsDragged || IsUnderMouse(widget));
    }

    // To the one that takes its place, before it is removed. That one is hovered already, so nobody is told
    void ScreenMouse::HandOver(Widget& from, Widget& to) {
        if (m_Pointed && IsInOrSame(*m_Pointed, from))
            m_Pointed = &to;

        std::replace(m_Under.begin(), m_Under.end(), &from, &to);
        for (auto& [button, press] : m_Pressed) {
            if (press.Pressed == &from)
                press.Pressed = &to;
        }
    }

    // Before it is deleted
    void ScreenMouse::Forget(const Widget& widget) {
        std::erase(m_Under, &widget);
        std::erase_if(m_Pressed, [&](const auto& press) { return press.second.Pressed == &widget; });
        if (m_Pointed == &widget)
            m_Pointed = nullptr;
    }
}
