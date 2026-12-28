#include "ScreenFocus.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

#include <Core/ScreenKeys.h>

#include "Choice.h"
#include "FocusWay.h"
#include "HeldKey.h"
#include "Highlight.h"
#include "Screen.h"
#include "ScrollArea.h"

namespace Thane {
    static std::vector<AABB2D> GetBoxes(const std::vector<Widget*>& all) {
        std::vector<AABB2D> boxes;
        for (const Widget* widget : all)
            boxes.push_back(widget->GetBox());

        return boxes;
    }

    static Widget* GetOne(const std::vector<Widget*>& all, std::optional<size_t> index) { return index ? all[*index] : nullptr; }

    static Widget* FindNearestThatWay(const AABB2D& from, Side side, const std::vector<Widget*>& all) {
        return GetOne(all, FocusWay::FindNearestThatWay(from, side, GetBoxes(all)));
    }

    static Widget* FindStraightAhead(const AABB2D& from, Side side, const std::vector<Widget*>& all) {
        return GetOne(all, FocusWay::FindStraightAhead(from, side, GetBoxes(all)));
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
        if (!widget.IsSeen())
            return;

        isOn &= widget.IsEnabled.Get();
        if (widget.CanFocus()) {
            if (isOn || widget.CanFocusWhenOff)
                found.push_back(&widget);
            return;
        }

        const size_t before = found.size();
        for (Widget* child : widget.GetSeenChildren())
            ListIn(*child, isOn, found);

        const ScrollArea* area = dynamic_cast<const ScrollArea*>(&widget);
        if (area && isOn && found.size() == before && area->StandsForItems())
            found.push_back(&widget);
    }

    // As ListIn, but from the inside out, so a frame in which nothing changes needs no list
    bool ScreenFocus::IsListed(const Widget& widget) {
        if (!CanHave(widget))
            return false;

        for (const Widget* around = &widget; around; around = around->m_Parent) {
            if (!around->IsSeen() || (around != &widget && around->CanFocus()))
                return false;
        }

        return true;
    }

    std::vector<Widget*> ScreenFocus::ListAll() const {
        std::vector<Widget*> all;
        ListIn(m_Screen, true, all);

        return all;
    }

    // The game may have turned an item on, and a list can't notice that by itself. So each key asks anew
    void ScreenFocus::AskAgain(Widget& widget) {
        if (ScrollArea* area = dynamic_cast<ScrollArea*>(&widget))
            area->AskAgain();
        for (Widget* child : widget.GetChildren())
            AskAgain(*child);
    }

    Widget* ScreenFocus::FindFirst(const std::vector<Widget*>& all) const {
        const auto wanted = std::find_if(all.begin(), all.end(), [](const Widget* widget) { return widget->StartsFocused; });
        return wanted != all.end() ? *wanted : all.front();
    }

    Widget* ScreenFocus::FindNearest(const std::vector<Widget*>& all) const { return GetOne(all, FocusWay::FindNearest(m_LastBox, GetBoxes(all))); }

    // The one from SetNext, if it can have the focus right now
    Widget* ScreenFocus::FindNamed(Side side, const std::vector<Widget*>& all) const {
        const auto wanted = m_Focused->m_Next.find(side);
        if (wanted == m_Focused->m_Next.end())
            return nullptr;

        Widget* named = Screen::FindWidget(m_Screen, wanted->second);
        if (!named || !named->CanFocus())
            m_Screen.ReportNoNext(*m_Focused, wanted->second, named);

        return named && named->CanFocus() && std::find(all.begin(), all.end(), named) != all.end() ? named : nullptr;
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
            Widget* found = FindStraightAhead(FocusWay::MoveBeforeAll(m_Focused->m_Box, side, GetBoxes(inside)), side, inside);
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
    bool ScreenFocus::IsInView(const Widget& widget, const Widget* from) {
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
            if (IsInView(*widget, m_Focused)) {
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

    // Each area in which nothing of it is seen was last scrolled by keys, and not by the wheel or the game
    bool ScreenFocus::IsPassedByKeys(const Widget& widget) {
        bool isPassed = false;
        for (const ScrollArea* area = FindAreaAround(widget); area; area = FindAreaAround(*area)) {
            const Vec2f seen = widget.m_Box.GetSharedPart(area->GetView()).GetSize();
            const bool isHidden = seen.X <= 0.0f || seen.Y <= 0.0f;
            if (isHidden && !area->WasScrolledByKeys())
                return false;

            isPassed |= isHidden;
        }

        return isPassed;
    }

    // The innermost one. But if keys have read on past the focus in one further out, that one scrolls back first, and a list in it isn't asked before
    ScrollArea* ScreenFocus::FindFirstArea(Side side) const {
        ScrollArea* first = FindAreaAround(*m_Focused);
        for (ScrollArea* area = first; area; area = FindAreaAround(*area)) {
            const bool scrollsThatWay = area->ScrollsForKeys() && area->ScrollsAlong(FocusWay::IsSideways(side) ? 0 : 1);
            if (scrollsThatWay && FocusWay::IsPastView(m_Focused->m_Box, area->GetView(), side))
                first = area;
        }

        return first;
    }

    // False if there is nothing that way. In an area what is in it comes first. A list knows its next item, however many are off on the way. Any other scrolls to its end before it is left or goes around, so also words at the end can be read. One that isn't straight ahead comes last, for the holes in a grid
    bool ScreenFocus::GoThatWay(Side side) {
        const std::vector<Widget*> all = ListAll();
        if (Widget* named = FindNamed(side, all))
            return Give(named);

        const std::vector<Widget*> reachable = FindReachable(all);
        for (ScrollArea* area = FindFirstArea(side); area; area = FindAreaAround(*area)) {
            if (!area->ScrollsAlong(FocusWay::IsSideways(side) ? 0 : 1))
                continue;

            Widget* item = FocusWay::IsSideways(side) ? nullptr : area->FindInOrder(m_Focused, side == Side::Bottom);
            if (item || !m_Focused)
                return Give(item);

            const std::vector<Widget*> inside = FindInside(*area, reachable);
            Widget* ahead = FindStraightAhead(m_Focused->m_Box, side, inside);
            Widget* around = ahead ? nullptr : FindAtOtherEnd(side, FindInside(*area, all), area);
            Widget* next = ahead || around ? ahead : FindNearestThatWay(m_Focused->m_Box, side, inside);
            if (next && !FocusWay::IsPastView(m_Focused->m_Box, area->GetView(), side))
                return Enter(next, all, side);
            if (area->ScrollsForKeys() && area->ScrollByKeys(FocusWay::GetScrollWay(side)))
                return true;

            if (area->GoesAround && !FocusWay::IsSideways(side))
                around = FindEndIn(*area, side == Side::Bottom, around);
            if (!m_Focused)
                return false;
            if (around && around != m_Focused)
                return Enter(around, all, side);
        }

        if (Widget* ahead = FindStraightAhead(m_Focused->m_Box, side, reachable))
            return Enter(ahead, all, side);

        Widget* around = FindAtOtherEnd(side, all);
        ScrollArea* entered = around && !FocusWay::IsSideways(side) ? FindAreaAround(*around) : nullptr;
        if (entered && !IsInside(*m_Focused, *entered))
            around = FindEndIn(*entered, side == Side::Bottom, around);

        return m_Focused && Enter(around ? around : FindNearestThatWay(m_Focused->m_Box, side, reachable), all, side);
    }

    // An area stands for what is in it, and leads to the nearest of that. A list that stands for its items is asked from the side the key comes from. If all are off, it is as if it weren't there
    bool ScreenFocus::Enter(Widget* found, const std::vector<Widget*>& all, Side side) {
        const std::vector<Widget*> inside = dynamic_cast<const ScrollArea*>(found) ? FindInside(*found, all) : std::vector<Widget*>();
        if (!inside.empty())
            found = FindNearest(inside);

        ScrollArea* list = dynamic_cast<ScrollArea*>(found);
        Widget* item = list ? list->FindInOrder(nullptr, side != Side::Top) : found;
        if (item || !list)
            return Give(item);

        return m_Focused && GoThatWay(side);
    }

    // True if something had to scroll for it. The boxes are those of the last layout, so each area tells the next one how far it moves
    bool ScreenFocus::Show() {
        const AABB2D& box = m_Focused->m_Box;
        Vec2f moved;
        for (ScrollArea* area = FindAreaAround(*m_Focused); area; area = FindAreaAround(*area))
            moved += area->ScrollTo(box.GetMoved(moved));

        return moved != Vec2f();
    }

    // After a layout. True if that began with another focus, such as in a menu that has just opened or the one behind it, or if it had to scroll to the new one
    bool ScreenFocus::NeedsLayout() {
        const bool isPlaced = m_Focused && m_Focused->m_PlacedIn == m_Screen.m_PlacedIn;
        if (!isPlaced)
            return false;

        const bool isLit = IsHighlighted(*m_Focused);
        const bool isNew = Highlight::IsByKeys() && isLit && Highlight::Get() != m_Focused;
        return (isNew && Show()) || m_Focused->m_LookState.IsFocused != isLit;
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
            Widget* item = list->FindInOrder(nullptr, isForward);
            return item || !m_Focused ? item : FindInOrder(isForward, ListAll());
        }

        ScrollArea* area = next ? FindAreaAround(*next) : nullptr;
        return area && (area != around || isAtEnd) ? FindEndIn(*area, isForward, next) : next;
    }

    // Also one that is off, but not one that is hidden, because a game shows those again with other words. A list is as long as it has items. A screen that is hidden as a whole changes nothing
    bool ScreenFocus::IsStillThere(const Widget& widget) {
        const ScrollArea* area = dynamic_cast<const ScrollArea*>(&widget);
        if (area && !area->StandsForItems())
            return false;

        for (const Widget* around = &widget; around && around->m_Parent; around = around->m_Parent) {
            if (!around->IsSeen())
                return false;
        }

        return true;
    }

    std::vector<WidgetLink> ScreenFocus::ListParents(const Widget& widget) {
        std::vector<WidgetLink> parents;
        for (Widget* parent = widget.m_Parent; parent; parent = parent->m_Parent)
            parents.push_back(parent);

        return parents;
    }

    // The closest parent of the focus that wasn't removed. Nothing if none ever had the focus
    Widget* ScreenFocus::FindGroup() const {
        const auto group = std::find_if(m_Parents.begin(), m_Parents.end(), [](const WidgetLink& parent) { return parent.Get(); });
        return group != m_Parents.end() ? group->Get() : nullptr;
    }

    bool ScreenFocus::HasKnownInside(const Widget& group) const {
        return std::any_of(m_Known.begin(), m_Known.end(), [&](const WidgetLink& known) { return known && (known == &group || IsInside(*known, group)); });
    }

    // Those that came for all that were there, from the inside out. The focus starts in them as in a menu that opens. None if one of the old ones is still there
    std::vector<Widget*> ScreenFocus::FindReplacements(const std::vector<Widget*>& all) const {
        for (const WidgetLink& group : m_Parents) {
            if (!group)
                continue;
            if (HasKnownInside(*group))
                return {};
            if (const std::vector<Widget*> inside = FindInside(*group, all); !inside.empty())
                return inside;
        }

        return m_Parents.empty() ? all : std::vector<Widget*>();
    }

    // Not if it only stands in while the group is empty, such as a button beside the answers. Once the player chooses that one, its own group counts
    bool ScreenFocus::IsInGroup(const Widget& widget) const {
        const Widget* group = FindGroup();
        return !group || IsInside(widget, *group);
    }

    bool ScreenFocus::IsGroupFilledAgain() const {
        const Widget* group = FindGroup();
        return group && !HasKnownInside(*group) && !FindInside(*group, ListAll()).empty();
    }

    // Who could have the focus together with this one. The list around it too, because it hasn't made all its items. Only when the focus has moved, so a frame in which nothing changes looks for nobody
    void ScreenFocus::NoteGroup() {
        m_LastBox = m_Focused->m_Box;
        if (!m_Known.empty() && m_Known.front() == m_Focused)
            return;

        m_Parents = ListParents(*m_Focused);
        m_Known = { m_Focused, FindAreaAround(*m_Focused) };
        for (Widget* widget : ListAll())
            m_Known.push_back(widget);
    }

    // A list that has none stands for nothing any more, so the next round goes on without it. What the game is asked for may close the screen
    Widget* ScreenFocus::FindNew() {
        for (std::vector<Widget*> all = ListAll(); m_Screen.IsOpen() && !all.empty(); all = ListAll()) {
            const std::vector<Widget*> replacements = FindReplacements(all);
            const bool startsAnew = !replacements.empty();
            Widget* found = startsAnew ? FindFirst(replacements) : FindNearest(all);
            ScrollArea* list = dynamic_cast<ScrollArea*>(found);
            if (!list)
                return found;
            if (Widget* item = startsAnew ? list->FindInOrder(nullptr, true) : list->FindNearestItem(m_LastBox))
                return item;
        }

        return nullptr;
    }

    // After each layout and before each key, because the one that had the focus can be gone, hidden or off by then
    void ScreenFocus::Refresh() {
        const bool isGone = !m_Focused || !IsListed(*m_Focused);
        if (isGone || !IsInGroup(*m_Focused)) {
            std::erase_if(m_Known, [](const WidgetLink& known) { return !known || !IsStillThere(*known); });
            if (isGone || IsGroupFilledAgain()) {
                m_Focused = nullptr;
                m_Focused = FindNew();
            }
        }

        if (m_Focused && IsInGroup(*m_Focused))
            NoteGroup();
        if (HasKeys())
            HeldKey::EndUnlessFor(m_Focused);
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
        m_LastBox = widget.m_Box;
        m_Parents = ListParents(widget);
        Highlight::MoveTo(&widget);
    }

    bool ScreenFocus::HasKeys() const { return ScreenKeys::GetScreen() == &m_Screen; }

    // There is only one highlight, so on all other screens nothing has it
    bool ScreenFocus::IsHighlighted(const Widget& widget) const {
        if (Highlight::IsByKeys())
            return m_Focused == &widget && HasKeys();

        Widget* pointed = m_Screen.GetMouse().GetPointed();
        return pointed && (pointed == &widget || &FindOutermost(*pointed) == &widget);
    }

    // When a frame begins, after its keys. The look is still that of the last picture, so a key that was pressed before that was there doesn't count. A button on another screen that was hidden keeps its old look
    void ScreenFocus::BeginFrame() {
        if (Highlight::IsByKeys() && HasKeys() && m_Focused && m_Focused->m_LookState.IsFocused)
            Highlight::MoveTo(m_Focused);
    }

    // A key acts on what the player sees: the focus has the highlight and is in view. Otherwise it only shows the focus. What keys have scrolled away themselves lets one go on that only looks for the next. While a button of the mouse is held, keys do nothing
    bool ScreenFocus::ShowsAlready(bool onlyGoesOn) {
        if (m_Screen.GetMouse().HoldsMouse())
            return false;

        AskAgain(m_Screen);
        Highlight::Use(HighlightedBy::Keys);
        Refresh();
        if (!m_Focused)
            return false;

        const bool canGoOn = onlyGoesOn && IsPassedByKeys(*m_Focused);
        if (Highlight::Get() == m_Focused && (canGoOn || IsInView(*m_Focused)))
            return true;

        Show();
        m_Focused->PlaySoundOf(&Look::Focused);
        return false;
    }

    // False if it has it already or there is none. The game may have closed the screen or removed the widget while it was asked for items on the way
    bool ScreenFocus::Give(Widget* widget) {
        if (!widget || !widget->m_Screen || widget == m_Focused)
            return false;

        Remember(*widget);
        Show();
        widget->PlaySoundOf(&Look::Focused);

        return true;
    }

    // One press does one thing until it is let go, also if that was only to show the focus. At the end it does nothing more either, or a list would be asked for all that is off at each repeat. The widget is asked first, because a slider changes by it. While the key that led to it is still held it doesn't, or the volume would jump
    void ScreenFocus::Move(Side side) {
        const bool isUsedUp = HeldKey::GetUse() == KeyUse::Presses || HeldKey::GetUse() == KeyUse::NothingMore;
        if (isUsedUp)
            return;

        const bool wouldChange = m_Focused && FocusWay::IsSideways(side) && m_Focused->ChangesSideways();
        if (!ShowsAlready(!wouldChange))
            return HeldKey::EndUse();

        Widget& widget = *m_Focused;
        const bool isChanged = FocusWay::IsSideways(side) && widget.IsUsable() && widget.ChangesSideways();
        if (isChanged && widget.m_Next.contains(side))
            m_Screen.ReportUnusedNext(widget, widget.m_Next.at(side));
        if (isChanged && HeldKey::GetUse() == KeyUse::GoesThatWay)
            return;

        if (IsInView(widget) && widget.IsUsable() && widget.OnMove(side)) {
            HeldKey::UseFor(KeyUse::Changes, &widget);
            return;
        }

        HeldKey::UseFor(KeyUse::GoesThatWay);
        if (m_Focused && !GoThatWay(side))
            HeldKey::EndUse();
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

        HeldKey::UseFor(KeyUse::Presses, &widget);
        if (HeldKey::Presses(widget))
            widget.OnPress();
    }
}
