#include "List.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "Screen.h"

namespace Thane {
    static constexpr float s_SmallestStep = 1.0f;
    static constexpr float s_SameWidth = 0.01f;

    class ListItem : public Row {
    public:
        ListItem(List& list, size_t index) : Index(index), m_List(list) {
            Width = Thane::Size::Fill();
            Align = Thane::Align::Center;
        }

        const size_t Index;

    protected:
        bool CanFocus() const override { return true; }

        // Another press in the same frame may have deleted it
        void OnPress() override {
            m_List.Count.Update();
            if (Index < m_List.Count.Get())
                m_List.OnChoose(Index);
        }

        std::string_view GetEngineTypeName() const override { return {}; }

    private:
        List& m_List;
    };

    void List::Refresh() {
        m_IsOld = true;
        m_Highlighted.reset();
        AskAgain();
        AskForParts();
    }

    std::vector<ListItem*> List::GetItems() const {
        std::vector<ListItem*> items;
        for (Widget* child : GetChildren()) {
            if (ListItem* item = dynamic_cast<ListItem*>(child))
                items.push_back(item);
        }

        return items;
    }

    ListItem* List::FindItem(size_t index) const {
        const std::vector<ListItem*> items = GetItems();
        const auto found = std::find_if(items.begin(), items.end(), [&](const ListItem* item) { return item->Index == index; });
        return found != items.end() ? *found : nullptr;
    }

    // Counted down from the top of the first item. An area around the list can cut it too, and may have scrolled since the last layout. Out of its view this has no height
    List::SeenHeight List::FindSeenHeight() const {
        const AABB2D& view = GetView();
        float cutAbove = 0.0f, cutBelow = 0.0f, moved = 0.0f;
        for (const Widget* around = m_Parent; around; around = around->m_Parent) {
            if (const ScrollArea* area = dynamic_cast<const ScrollArea*>(around)) {
                moved += area->GetScrolled().Y - area->GetScrolledWhenPlaced().Y;
                cutAbove = std::max(cutAbove, view.Max.Y + moved - area->GetView().Max.Y);
                cutBelow = std::max(cutBelow, area->GetView().Min.Y - view.Min.Y - moved);
            }
        }

        const float height = GetViewSize().Y, start = GetScrolled().Y + std::min(cutAbove, height);
        return { start, std::max(GetScrolled().Y + height - cutBelow, start) };
    }

    // One more on each side, so that keys find the next one. Before the first one is there, nobody knows how high they are
    List::Range List::FindSeen() const {
        const size_t count = Count.Get();
        if (count == 0 || m_LargestItem.Y <= 0.0f)
            return { 0, std::min(count, (size_t)1) };

        const SeenHeight seen = FindSeenHeight();
        const float step = std::max(GetStep(), s_SmallestStep);
        const size_t first = (size_t)std::max(std::floor(seen.Start / step) - 1.0f, 0.0f);
        const size_t end = (size_t)std::ceil(seen.End / step) + 1;

        return { std::min(first, count), std::min(end, count) };
    }

    std::optional<size_t> List::FindFocused() const {
        const ListItem* item = m_Screen ? dynamic_cast<const ListItem*>(m_Screen->GetFocus().Get()) : nullptr;
        return item && item->GetParent() == this ? std::optional(item->Index) : std::nullopt;
    }

    // Those that are seen, and the one with the focus with its neighbors, because it can be far outside when the player only scrolls
    std::vector<size_t> List::ListNeeded() const {
        std::vector<size_t> needed;
        const Range seen = FindSeen();
        for (size_t i = seen.First; i < seen.End; i++)
            needed.push_back(i);

        const std::optional<size_t> focused = FindFocused();
        for (size_t i = focused ? *focused - std::min(*focused, (size_t)1) : 1; focused && i < std::min(*focused + 2, Count.Get()); i++) {
            if (i < seen.First || i >= seen.End)
                needed.push_back(i);
        }

        return needed;
    }

    // Those that have gone count too, until Refresh. Without a Width of its own the list would else get narrower when the longest one leaves
    Vec2f List::MeasureItems(const Vec2f& view) const {
        float width = 0.0f, height = 0.0f;
        for (const ListItem* item : GetItems()) {
            const Vec2f size = MeasureWithoutEnd(*item, view);
            width = std::max(width, size.X);
            height = std::max(height, size.Y);
        }

        if (!HasRoomToFill(X))
            width = std::max(width, std::min(m_ItemWidth, view.X));
        const bool isSameWidth = std::abs(m_ItemWidth - (HasRoomToFill(X) ? view.X : width)) <= s_SameWidth;

        return { width, isSameWidth ? std::max(height, m_LargestItem.Y) : height };
    }

    // All are as high as the highest that was seen, because the others don't exist yet
    Vec2f List::MeasureInside(const Vec2f& view) const {
        const Vec2f largest = MeasureItems(view);
        const float count = (float)Count.Get();

        return { largest.X, largest.Y > 0.0f && count > 0.0f ? count * (largest.Y + Gap) - Gap : 0.0f };
    }

    // The list itself, or the area around it in which it is as high as all its items
    ScrollArea* List::FindScrolling() {
        for (Widget* around = this; around; around = around->m_Parent) {
            ScrollArea* area = dynamic_cast<ScrollArea*>(around);
            if (area && area->GetSeenPart(Y).Length < 1.0f)
                return area;
        }

        return nullptr;
    }

    // When a higher one comes, or the words break at another width, the one with the focus stays where it is seen, all of it. If it isn't seen, the same item stays at the top
    void List::KeepInPlace(float stepBefore) {
        const SeenHeight seen = FindSeenHeight();
        float start = seen.Start * GetStep() / stepBefore;

        if (const std::optional<size_t> focused = FindFocused()) {
            const float height = seen.End - seen.Start, top = (float)*focused * stepBefore - seen.Start;
            const bool wasSeen = top > -stepBefore && top < height;
            if (wasSeen)
                start = (float)*focused * GetStep() - std::clamp(top, 0.0f, std::max(height - m_LargestItem.Y, 0.0f));
        }

        ScrollArea* scrolling = FindScrolling();
        if (scrolling && scrolling->MoveBy({ 0.0f, start - seen.Start }))
            AskForParts();
    }

    // Once it is placed there is room to fill, also in a list without a Width
    bool List::HasRoomToFill(int axis) const { return ScrollArea::HasRoomToFill(axis) || (axis == X && m_IsPlacingItem); }

    // Counted from the view, because far down a float knows no half pixels, and some rows would come closer than others
    void List::PlaceItem(ListItem& item) {
        const AABB2D& view = GetView();
        const double fromView = (double)item.Index * GetStep() - GetScrolledWhenPlaced().Y;
        const float top = (float)(view.Max.Y - fromView);

        m_IsPlacingItem = true;
        PlaceChild(item, { { view.Min.X, top - m_LargestItem.Y }, { view.Max.X, top } });
        m_IsPlacingItem = false;
    }

    void List::PlaceInside(const AABB2D&) {
        const Vec2f view = GetViewSize();
        const float stepBefore = m_LargestItem.Y > 0.0f ? GetStep() : 0.0f;
        m_LargestItem = MeasureItems(view);
        m_ItemWidth = view.X;
        if (stepBefore > 0.0f && GetStep() != stepBefore)
            KeepInPlace(stepBefore);

        for (ListItem* item : GetItems())
            PlaceItem(*item);

        const std::vector<size_t> needed = ListNeeded();
        if (std::any_of(needed.begin(), needed.end(), [this](size_t index) { return !FindItem(index); }))
            AskForParts();
    }

    // Only here the game is asked, and never in the middle of a layout. How many there are comes first, or it would be asked for one that is gone
    void List::UpdateParts() {
        ScrollArea::UpdateParts();
        Count.Update();
        if (!m_Screen)
            return;

        const std::vector<size_t> needed = ListNeeded();
        RemoveOthers(needed);
        if (std::exchange(m_IsOld, false))
            MakeAgain();

        MakeMissing(needed);
        SortItems();
        TellFocus();
    }

    // Each gets a new row, because the game may have set something on the old one
    void List::MakeAgain() {
        m_ItemWidth = 0.0f;
        for (ListItem* old : GetItems()) {
            const bool isGone = !old->m_Screen;
            if (isGone)
                continue;

            ListItem& item = Add<ListItem>(*this, old->Index);
            item.m_Box = old->m_Box;
            item.m_PlacedIn = old->m_PlacedIn;
            item.TakeLinks(*old);
            m_Screen->GetMouse().HandOver(*old, item);

            old->Remove();
            ShowItem(item, item.Index);
        }
    }

    void List::RemoveOthers(const std::vector<size_t>& needed) {
        for (ListItem* item : GetItems()) {
            if (std::find(needed.begin(), needed.end(), item->Index) == needed.end())
                item->Remove();
        }
    }

    void List::MakeMissing(const std::vector<size_t>& needed) {
        for (size_t index : needed) {
            if (m_Screen && !FindItem(index))
                ShowItem(Add<ListItem>(*this, index), index);
        }
    }

    // Nothing if that item can't have the focus or can't be seen, such as one that is only a gap. Such a one goes at once, because there may be many of them. The other gets its place, because the next key may come before a layout
    ListItem* List::MakeForKeys(size_t index) {
        const bool wasThere = FindItem(index) != nullptr;
        MakeMissing({ index });
        if (ListItem* made = wasThere ? nullptr : FindItem(index))
            made->UpdateNewValues();

        ListItem* item = FindItem(index);
        if (!item)
            return nullptr;

        if (ScreenFocus::CanHave(*item)) {
            PlaceItem(*item);
            if (item->IsSeen())
                return item;
        }

        if (!wasThere)
            DeleteAtOnce(*item);

        return nullptr;
    }

    // Out of the list first, because what it holds may look for others there while it is deleted
    void List::DeleteAtOnce(ListItem& item) {
        item.Remove();
        const auto place = std::find_if(m_Children.begin(), m_Children.end(), [&](const Scope<Widget>& child) { return child.get() == &item; });
        const Scope<Widget> gone = std::move(*place);
        m_Children.erase(place);
    }

    // The next one may not exist yet, or be off, so the game is asked for each on the way. Without one to start after, from the beginning or from the end. A list in which all are off notes that, or it would ask for all of them in every frame
    Widget* List::FindInOrder(const Widget* after, bool isForward) {
        Count.Update();
        const ListItem* start = dynamic_cast<const ListItem*>(after);
        if (!m_Screen || (after && !start))
            return nullptr;

        const size_t count = Count.Get();
        size_t left = count;
        if (start)
            left = isForward ? count - std::min(start->Index + 1, count) : std::min(start->Index, count);

        for (; left > 0 && m_Screen; left--) {
            const size_t index = isForward ? count - left : left - 1;
            if (ListItem* item = MakeForKeys(index))
                return item;
        }

        if (!after)
            m_AllOffOf = count;

        return nullptr;
    }

    // For a focus that is lost while everything in view is off. From its place in both directions
    Widget* List::FindNearestItem(const AABB2D& box) {
        Count.Update();
        const size_t count = Count.Get();
        if (!m_Screen || count == 0)
            return nullptr;

        const float fromTop = GetView().Max.Y - box.Max.Y + GetScrolledWhenPlaced().Y;
        const float place = std::max(std::round(fromTop / std::max(GetStep(), s_SmallestStep)), 0.0f);
        const size_t start = std::min((size_t)place, count - 1);
        for (size_t away = 0; away < count && m_Screen; away++) {
            if (ListItem* below = start + away < count ? MakeForKeys(start + away) : nullptr)
                return below;
            if (ListItem* above = away > 0 && start >= away && m_Screen ? MakeForKeys(start - away) : nullptr)
                return above;
        }

        m_AllOffOf = count;
        return nullptr;
    }

    // Only when it has changed, or after Refresh, because another item may stand there. By mouse and by keys, as there is one highlight.
    // Noted last, so a Refresh in OnFocus doesn't tell it again and again
    void List::TellFocus() {
        std::optional<size_t> highlighted;
        for (const ListItem* item : GetItems()) {
            if (m_Screen && m_Screen->GetFocus().IsHighlighted(*item))
                highlighted = item->Index;
        }

        const bool isNew = highlighted && highlighted != m_Highlighted;
        if (isNew)
            OnFocus(*highlighted);

        m_Highlighted = highlighted;
    }

    // The order in which Tab goes through them
    void List::SortItems() {
        const auto getIndex = [](const Scope<Widget>& child) {
            const ListItem* item = dynamic_cast<const ListItem*>(child.get());
            return item ? item->Index : std::numeric_limits<size_t>::max();
        };
        std::stable_sort(m_Children.begin(), m_Children.end(), [&](const Scope<Widget>& first, const Scope<Widget>& second) { return getIndex(first) < getIndex(second); });
    }
}
