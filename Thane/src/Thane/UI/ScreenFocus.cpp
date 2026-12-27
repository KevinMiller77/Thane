#include "ScreenFocus.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <string>
#include <tuple>
#include <utility>

#include "Choice.h"
#include "Screen.h"
#include "ScrollArea.h"

namespace Thane {
    static constexpr float s_AcrossCounts = 2.0f;
    static constexpr float s_Touches = 0.01f;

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

    struct SideSpan {
        float Start;
        float End;
    };

    static bool IsSideways(Side side) { return side == Side::Left || side == Side::Right; }

    // Turned so that it always goes up in that direction
    static SideSpan GetSpan(const AABB2D& box, Side side) {
        const int axis = IsSideways(side) ? 0 : 1;
        const bool isBackwards = side == Side::Left || side == Side::Bottom;
        return isBackwards ? SideSpan { -box.Max[axis], -box.Min[axis] } : SideSpan { box.Min[axis], box.Max[axis] };
    }

    // Seen from the side, one is at least partly in front of the other. Two rows without a gap only touch
    static bool IsStraightAhead(const AABB2D& from, const AABB2D& to, Side side) {
        const Side across = IsSideways(side) ? Side::Top : Side::Right;
        const SideSpan here = GetSpan(from, across), there = GetSpan(to, across);
        return std::min(here.End, there.End) - std::max(here.Start, there.Start) > s_Touches;
    }

    // Beside the straight way counts more. Of those that overlap or touch, as cards in a hand do, the one that begins first. Nothing if it isn't in that direction
    static std::optional<std::tuple<float, float, float>> GetDistanceThatWay(const AABB2D& from, const AABB2D& to, Side side) {
        const SideSpan here = GetSpan(from, side), there = GetSpan(to, side);
        const Side across = IsSideways(side) ? Side::Top : Side::Right;
        const SideSpan hereAcross = GetSpan(from, across), thereAcross = GetSpan(to, across);

        const float toMiddle = ((there.Start - here.Start) + (there.End - here.End)) * 0.5f;
        const bool overlaps = there.Start < here.End - s_Touches;
        if (toMiddle <= 0.0f || (overlaps && !IsStraightAhead(from, to, side)))
            return std::nullopt;

        const bool hasGap = there.Start > here.End + s_Touches;
        const float gapAcross = GetGap(hereAcross.Start, hereAcross.End, thereAcross.Start, thereAcross.End);
        const float betweenMiddles = std::abs(thereAcross.Start + thereAcross.End - hereAcross.Start - hereAcross.End) * 0.5f;

        return std::tuple { std::max(there.Start - here.End, 0.0f) + gapAcross * s_AcrossCounts, hasGap ? 0.0f : there.Start - here.Start, betweenMiddles };
    }

    // As an area counts, with down as plus
    static Vec2f GetWay(Side side) {
        const float way = side == Side::Right || side == Side::Bottom ? 1.0f : -1.0f;
        return IsSideways(side) ? Vec2f(way, 0.0f) : Vec2f(0.0f, way);
    }

    static AABB2D MoveBefore(const AABB2D& box, const AABB2D& all, Side side) {
        const float distance = GetSpan(all, side).Start - GetSpan(box, side).End;
        const float moved = side == Side::Left || side == Side::Bottom ? -distance : distance;
        return box.GetMoved(IsSideways(side) ? Vec2f(moved, 0.0f) : Vec2f(0.0f, moved));
    }

    bool ScreenFocus::CanHave(const Widget& widget) {
        return widget.CanFocus() && (widget.IsUsable() || (widget.CanFocusWhenOff && widget.m_Screen));
    }

    // Whether a key could do something there at some time, also while all of them are off or hidden
    bool ScreenFocus::HasAnyInside(const Widget& widget) {
        return std::any_of(widget.m_Children.begin(), widget.m_Children.end(), [](const Scope<Widget>& child) {
            return !child->m_IsRemoved && (child->CanFocus() || HasAnyInside(*child));
        });
    }

    // What is inside of one that can have the focus belongs to it, such as the arrows of a Choice. A list has only made what is seen, so if none of that can have it, the list itself stands for the others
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

        const size_t before = found.size();
        for (Widget* child : widget.GetShownChildren()) {
            if (child->m_PlacedIn == widget.m_PlacedIn)
                ListIn(*child, isOn, found);
        }

        const ScrollArea* area = dynamic_cast<const ScrollArea*>(&widget);
        if (area && isOn && found.size() == before && area->CountItems() > 0)
            found.push_back(&widget);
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
        std::erase_if(all, [&](const Widget* widget) {
            const ScrollArea* list = dynamic_cast<const ScrollArea*>(widget);
            return list && std::find(m_AllOff.begin(), m_AllOff.end(), ListAllOff { list, list->CountItems() }) != m_AllOff.end();
        });

        return all;
    }

    // Without one it isn't asked again before the next key, unless it has more or fewer items. It asks the game for each one that is off, and that would be every frame
    Widget* ScreenFocus::AskForItem(ScrollArea& list, bool isFromStart) {
        Widget* item = list.FindInOrder(nullptr, isFromStart);
        if (!item)
            m_AllOff.push_back({ &list, list.CountItems() });

        return item;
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

    // The one from SetNext, if it can have the focus right now
    Widget* ScreenFocus::FindNamed(Side side, const std::vector<Widget*>& all) const {
        const auto wanted = m_Focused->m_Next.find(side);
        if (wanted == m_Focused->m_Next.end())
            return nullptr;

        Widget* named = Screen::FindWidget(m_Screen, wanted->second);
        if (!named || !named->CanFocus())
            m_Screen.ReportNoNext(*m_Focused, wanted->second, named);

        return std::find(all.begin(), all.end(), named) != all.end() ? named : nullptr;
    }

    Widget* ScreenFocus::FindNearestThatWay(const AABB2D& from, Side side, const std::vector<Widget*>& all) {
        Widget* nearest = nullptr;
        std::optional<std::tuple<float, float, float>> shortest;
        for (Widget* widget : all) {
            const auto distance = GetDistanceThatWay(from, widget->m_Box, side);
            if (!distance || (shortest && *shortest <= *distance))
                continue;

            nearest = widget;
            shortest = distance;
        }

        return nearest;
    }

    Widget* ScreenFocus::FindStraightAhead(const AABB2D& from, Side side, std::vector<Widget*> all) {
        std::erase_if(all, [&](const Widget* widget) { return !IsStraightAhead(from, widget->m_Box, side); });
        return FindNearestThatWay(from, side, all);
    }

    bool ScreenFocus::IsInside(const Widget& widget, const Widget& parent) {
        const Widget* around = widget.m_Parent;
        while (around && around != &parent)
            around = around->m_Parent;

        return around != nullptr;
    }

    std::vector<Widget*> ScreenFocus::FindInside(const Widget& parent, const std::vector<Widget*>& all) {
        std::vector<Widget*> inside;
        std::copy_if(all.begin(), all.end(), std::back_inserter(inside), [&](const Widget* widget) { return IsInside(*widget, parent); });

        return inside;
    }

    // From the other end, as if the focus stood before all that is in the parent. If that leads back to where it is, a parent further out may have more
    Widget* ScreenFocus::FindAtOtherEnd(Side side, const std::vector<Widget*>& all, const Widget* outermost) const {
        for (const Widget* parent = m_Focused->m_Parent; parent && (!outermost || parent == outermost || IsInside(*parent, *outermost)); parent = parent->m_Parent) {
            if (!parent->GoesAround)
                continue;

            const std::vector<Widget*> inside = FindInside(*parent, all);
            AABB2D box = m_Focused->m_Box;
            for (const Widget* widget : inside)
                box = box.GetUnion(widget->m_Box);

            Widget* found = FindStraightAhead(MoveBefore(m_Focused->m_Box, box, side), side, inside);
            if (found && found != m_Focused)
                return found;
        }

        return nullptr;
    }

    ScrollArea* ScreenFocus::FindAreaAround(const Widget& widget) {
        for (Widget* around = widget.m_Parent; around; around = around->m_Parent) {
            if (ScrollArea* area = dynamic_cast<ScrollArea*>(around))
                return area;
        }

        return nullptr;
    }

    // At least a part of it. An area that is around the other one too is left out, because there it can scroll to it
    bool ScreenFocus::IsSeen(const Widget& widget, const Widget* from) {
        const bool hasSize = widget.m_Box.GetSize().X > 0.0f && widget.m_Box.GetSize().Y > 0.0f;
        AABB2D seen = widget.m_Box;
        for (const ScrollArea* area = FindAreaAround(widget); area; area = FindAreaAround(*area)) {
            if (!from || !IsInside(*from, *area))
                seen = seen.GetSharedPart(area->GetView());
        }

        return !hasSize || (seen.GetSize().X > 0.0f && seen.GetSize().Y > 0.0f);
    }

    // Those that are seen. An area in which none is seen stands for all that is in it, or nobody would get in there
    std::vector<Widget*> ScreenFocus::FindReachable(const std::vector<Widget*>& all) const {
        std::vector<Widget*> reachable;
        std::vector<ScrollArea*> areas;
        for (Widget* widget : all) {
            if (IsSeen(*widget, m_Focused)) {
                reachable.push_back(widget);
                continue;
            }

            ScrollArea* outermost = nullptr;
            for (ScrollArea* area = FindAreaAround(*widget); area && !IsInside(*m_Focused, *area); area = FindAreaAround(*area))
                outermost = area;
            if (std::find(areas.begin(), areas.end(), outermost) == areas.end())
                areas.push_back(outermost);
        }

        std::erase_if(areas, [&](const ScrollArea* area) { return !FindInside(*area, reachable).empty(); });
        reachable.insert(reachable.end(), areas.begin(), areas.end());

        return reachable;
    }

    // From the inside out
    std::vector<Vec2f> ScreenFocus::ListScrolled(const Widget& widget) {
        std::vector<Vec2f> scrolled;
        for (const ScrollArea* area = FindAreaAround(widget); area; area = FindAreaAround(*area))
            scrolled.push_back(area->GetScrolled());

        return scrolled;
    }

    bool ScreenFocus::IsScrolledByKeys() const { return m_Focused && !m_ScrolledByKeys.empty() && m_ScrolledByKeys == ListScrolled(*m_Focused); }
    void ScreenFocus::NoteScrolledByKeys() { m_ScrolledByKeys = ListScrolled(*m_Focused); }

    // Keys have scrolled on past the focus, and one leads back to it
    static bool IsAheadOfView(const AABB2D& box, const AABB2D& view, Side side) {
        return GetSpan(box, side).Start >= GetSpan(view, side).End;
    }

    // In an area what is in it comes first, and it scrolls to its end before it is left or goes around, so also words at the end can be read. One that isn't straight ahead comes last, for the holes in a grid
    void ScreenFocus::GoThatWay(Side side) {
        const std::vector<Widget*> all = ListAll();
        if (Widget* named = FindNamed(side, all))
            return Give(named);

        const std::vector<Widget*> reachable = FindReachable(all);
        for (ScrollArea* area = FindAreaAround(*m_Focused); area; area = FindAreaAround(*area)) {
            if (!area->ScrollsAlong(IsSideways(side) ? 0 : 1))
                continue;

            const std::vector<Widget*> inside = FindInside(*area, reachable);
            Widget* ahead = FindStraightAhead(m_Focused->m_Box, side, inside);
            Widget* around = ahead ? nullptr : FindAtOtherEnd(side, FindInside(*area, all), area);
            Widget* next = ahead || around ? ahead : FindNearestThatWay(m_Focused->m_Box, side, inside);
            if (next && !IsAheadOfView(m_Focused->m_Box, area->GetView(), side))
                return Enter(next, all, side);
            if (area->ScrollBy(GetWay(side) * area->WheelStep)) {
                NoteScrolledByKeys();
                return;
            }

            if (area->GoesAround && !IsSideways(side))
                around = FindEndIn(*area, side == Side::Bottom, around);
            if (!m_Focused)
                return;
            if (around && around != m_Focused)
                return Enter(around, all, side);
        }

        if (Widget* ahead = FindStraightAhead(m_Focused->m_Box, side, reachable))
            return Enter(ahead, all, side);

        Widget* around = FindAtOtherEnd(side, all);
        ScrollArea* entered = around && !IsSideways(side) ? FindAreaAround(*around) : nullptr;
        if (entered && !IsInside(*m_Focused, *entered))
            around = FindEndIn(*entered, side == Side::Bottom, around);
        if (m_Focused)
            Enter(around ? around : FindNearestThatWay(m_Focused->m_Box, side, reachable), all, side);
    }

    // An area stands for what is in it, and leads to the nearest of that. A list that stands for its items is asked from the side the key comes from. If all are off, it is as if it weren't there
    void ScreenFocus::Enter(Widget* found, const std::vector<Widget*>& all, Side side) {
        const std::vector<Widget*> inside = dynamic_cast<const ScrollArea*>(found) ? FindInside(*found, all) : std::vector<Widget*>();
        if (!inside.empty())
            found = FindNearest(inside);

        ScrollArea* list = dynamic_cast<ScrollArea*>(found);
        Widget* item = list ? AskForItem(*list, side != Side::Top) : found;
        if (item || !list)
            Give(item);
        else if (m_Focused)
            GoThatWay(side);
    }

    // True if something had to scroll for it. The boxes are those of the last layout, so each area tells the next one how far it moves
    bool ScreenFocus::Show() {
        const AABB2D& box = m_Focused->m_Box;
        Vec2f moved;
        for (ScrollArea* area = FindAreaAround(*m_Focused); area; area = FindAreaAround(*area))
            moved += area->ScrollTo(box.GetMoved(moved));

        return moved != Vec2f();
    }

    // After a layout that began with another focus, such as that of a menu that has just opened
    bool ScreenFocus::ShowNew() {
        return s_IsByKeys && m_IsActive && std::exchange(m_IsNew, false) && m_Focused && Show();
    }

    bool ScreenFocus::ScrollFirstIn(Widget& widget, const Vec2f& stick, float seconds) {
        ScrollArea* area = dynamic_cast<ScrollArea*>(&widget);
        if (area && area->ScrollByStick(stick, seconds))
            return true;

        const std::vector<Widget*> children = widget.GetShownChildren();
        return std::any_of(children.begin(), children.end(), [&](Widget* child) { return ScrollFirstIn(*child, stick, seconds); });
    }

    // Where the focus is, also when that is at its end. Only if nothing scrolls there, the first one that can move that way, such as a text above a button. The focus stays where it is
    void ScreenFocus::Scroll(const Vec2f& stick, float seconds) {
        bool canScrollHere = false;
        for (ScrollArea* area = m_Focused ? FindAreaAround(*m_Focused) : nullptr; area; area = FindAreaAround(*area)) {
            if (area->ScrollByStick(stick, seconds))
                return;

            canScrollHere |= area->GetSeenPart(0).Length < 1.0f || area->GetSeenPart(1).Length < 1.0f;
        }

        if (!canScrollHere)
            ScrollFirstIn(m_Screen, stick, seconds);
    }

    // Those that have the focus, or else the first on the screen
    Widget* ScreenFocus::FindTabs(const std::vector<Widget*>& all) const {
        const auto isTabs = [](Widget* widget) {
            const Choice* choice = dynamic_cast<const Choice*>(widget);
            return choice && choice->AsTabs && widget->IsUsable();
        };
        if (isTabs(m_Focused))
            return m_Focused;

        const auto first = std::find_if(all.begin(), all.end(), isTabs);
        return first != all.end() ? *first : nullptr;
    }

    // A list has only made some of its items, so it says itself which one is the first or the last
    Widget* ScreenFocus::FindEndIn(ScrollArea& area, bool isFirst, Widget* found) {
        Widget* end = area.FindInOrder(nullptr, isFirst);
        return end ? end : found;
    }

    // In the order in which they were added. The game is asked for items of a list, and may close the screen
    Widget* ScreenFocus::FindInOrder(bool isForward, const std::vector<Widget*>& all) {
        ScrollArea* around = FindAreaAround(*m_Focused);
        Widget* next = around ? around->FindInOrder(m_Focused, isForward) : nullptr;
        if (next || !m_Focused)
            return next;

        const auto place = std::find(all.begin(), all.end(), m_Focused);
        if (place == all.end())
            return nullptr;

        const bool isAtEnd = place == (isForward ? all.end() - 1 : all.begin());
        if (!isAtEnd)
            next = isForward ? *(place + 1) : *(place - 1);

        for (const Widget* parent = m_Focused->m_Parent; parent && !next; parent = parent->m_Parent) {
            const std::vector<Widget*> inside = FindInside(*parent, all);
            if (parent->GoesAround)
                next = isForward ? inside.front() : inside.back();
        }

        if (ScrollArea* list = dynamic_cast<ScrollArea*>(next)) {
            Widget* item = AskForItem(*list, isForward);
            return item || !m_Focused ? item : FindInOrder(isForward, ListAll());
        }

        ScrollArea* area = next ? FindAreaAround(*next) : nullptr;
        return area && (area != around || isAtEnd) ? FindEndIn(*area, isForward, next) : next;
    }

    Widget* ScreenFocus::FindNew() {
        for (std::vector<Widget*> all = ListAll(); !all.empty(); all = ListAll()) {
            Widget* found = m_HadOne ? FindNearest(all) : FindFirst(all);
            ScrollArea* list = dynamic_cast<ScrollArea*>(found);
            if (Widget* item = list ? AskForItem(*list, true) : found)
                return item;
        }

        return nullptr;
    }

    // After each layout and before each key, because the one that had the focus can be gone, hidden or off by then
    void ScreenFocus::Refresh() {
        if (!m_Focused || !IsListed(*m_Focused)) {
            m_Focused = nullptr;
            m_IsUnseen = true;
            m_Focused = FindNew();
            m_IsNew = m_Focused != nullptr;
        }

        if (m_Focused) {
            m_HadOne = true;
            m_LastBox = m_Focused->m_Box;
        }
        if (m_Pressed != m_Focused)
            Release();
        if (m_Moved && m_Moved != m_Focused)
            EndMove();
    }

    // The mouse points at the arrow of a Choice, but the whole of it has the focus
    Widget& ScreenFocus::FindOutermost(Widget& widget) {
        Widget* outermost = &widget;
        for (Widget* around = &widget; around; around = around->m_Parent) {
            if (around->CanFocus())
                outermost = around;
        }

        return *outermost;
    }

    // Also the one the mouse points at, so that keys go on from there
    void ScreenFocus::Remember(Widget& widget) {
        m_Focused = &widget;
        m_HadOne = true;
        m_IsUnseen = false;
        m_ScrolledByKeys.clear();
        m_LastBox = widget.m_Box;
    }

    // A screen that has just opened or come back shows its highlight only from now on
    void ScreenFocus::SetActive(bool isActive) {
        m_IsUnseen |= isActive && !m_IsActive;
        m_IsActive = isActive;
        if (!isActive)
            LetGo();
    }

    // Also before the screen goes, while its widgets can still tell the game
    void ScreenFocus::LetGo() {
        Release();
        EndMove();
    }

    // There is only one highlight, so on all other screens nothing has it
    bool ScreenFocus::IsHighlighted(const Widget& widget) const {
        if (s_IsByKeys)
            return m_IsActive && m_Focused == &widget;

        Widget* pointed = m_Screen.GetMouse().GetPointed();
        return pointed && (pointed == &widget || &FindOutermost(*pointed) == &widget);
    }

    const Widget* ScreenFocus::FindHighlighted() const {
        Widget* pointed = s_IsByKeys ? m_Focused : m_Screen.GetMouse().GetPointed();
        return pointed ? &FindOutermost(*pointed) : nullptr;
    }

    // The keys went to another screen after the last layout
    bool ScreenFocus::HasOldLook() const {
        const bool isPlaced = m_Focused && m_Focused->m_PlacedIn == m_Screen.m_PlacedIn;
        return isPlaced && m_Focused->m_LookState.IsFocused != IsHighlighted(*m_Focused);
    }

    // Before the layout of the next frame, so a key that was pressed before the picture was there doesn't count
    void ScreenFocus::NoteShown() {
        if (m_Focused && m_Focused->m_LookState.IsFocused)
            m_IsUnseen = false;
    }

    // A key only shows where the focus is, unless the player has already seen it there and it wasn't scrolled away since, or a key has just moved it there. What keys have scrolled away themselves lets one go on that only looks for the next. While a button of the mouse is held, keys do nothing
    bool ScreenFocus::ShowsAlready(bool onlyGoesOn) {
        if (m_Screen.GetMouse().HoldsMouse())
            return false;

        const Widget* highlighted = FindHighlighted();
        m_AllOff.clear();
        UseKeys();
        Refresh();
        if (!m_Focused)
            return false;

        const bool canGoOn = onlyGoesOn && IsScrolledByKeys();
        if (highlighted == m_Focused && !m_IsUnseen && m_IsActive && (canGoOn || IsSeen(*m_Focused)))
            return true;

        Show();
        m_Focused->PlaySoundOf(&Look::Focused);
        return false;
    }

    void ScreenFocus::Give(Widget* widget) {
        if (!widget || widget == m_Focused)
            return;

        Remember(*widget);
        Show();
        widget->PlaySoundOf(&Look::Focused);
    }

    // The widget is asked first, because a slider changes by it. While the key that led to it is still held it doesn't, or the volume would jump
    void ScreenFocus::Move(Side side) {
        const bool wouldChange = m_Focused && IsSideways(side) && m_Focused->ChangesSideways();
        if (!ShowsAlready(!wouldChange))
            return;

        Widget& widget = *m_Focused;
        const bool isChanged = IsSideways(side) && widget.IsUsable() && widget.ChangesSideways();
        if (isChanged && widget.m_Next.contains(side))
            m_Screen.ReportUnusedNext(widget, widget.m_Next.at(side));
        if (isChanged && m_CameBy == side)
            return;

        if (IsSeen(widget) && widget.IsUsable() && widget.OnMove(side)) {
            m_Moved = widget.m_Screen ? &widget : nullptr;
            return;
        }

        EndMove();
        if (!m_Focused)
            return;

        const Widget* before = m_Focused;
        GoThatWay(side);
        if (m_Focused != before)
            m_CameBy = side;
    }

    // When the key is let go, for a slider that says so once at the end
    void ScreenFocus::EndMove() {
        m_CameBy.reset();
        if (Widget* moved = std::exchange(m_Moved, nullptr))
            moved->OnDragEnd();
    }

    // The next page of the tabs, wherever the focus is, or without tabs the next widget
    void ScreenFocus::GoToPage(bool isForward) {
        const bool wasShown = ShowsAlready(true);
        if (!m_Focused || m_Screen.GetMouse().HoldsMouse())
            return;

        const std::vector<Widget*> all = ListAll();
        if (Widget* tabs = FindTabs(all))
            tabs->OnMove(isForward ? Side::Right : Side::Left);
        else if (wasShown)
            Give(FindInOrder(isForward, all));
    }

    // At once and not when it is let go, as with keys everywhere
    void ScreenFocus::Press() {
        if (!ShowsAlready(false))
            return;

        Widget& widget = *m_Focused;
        const bool isUsable = widget.IsUsable();
        widget.PlaySoundOf(isUsable ? &Look::Pressed : &Look::Disabled);
        if (!isUsable)
            return;

        m_Pressed = &widget;
        widget.OnPress();
    }

    // To the one that takes its place, before it is removed
    void ScreenFocus::HandOver(Widget& from, Widget& to) {
        for (Widget** widget : { &m_Focused, &m_Pressed, &m_Moved }) {
            if (*widget == &from)
                *widget = &to;
        }
    }

    // Before it is deleted. Its place is kept, and the nearest to that comes next
    void ScreenFocus::Forget(const Widget& widget) {
        if (m_Focused == &widget)
            m_Focused = nullptr;
        if (m_Pressed == &widget)
            m_Pressed = nullptr;
        if (m_Moved == &widget)
            m_Moved = nullptr;

        std::erase_if(m_AllOff, [&](const ListAllOff& list) { return list.List == &widget; });
    }
}
