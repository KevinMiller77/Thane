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

    // One more on each side, so that keys find the next one. Before the first one is there, nobody knows how high they are
    List::Range List::FindSeen() const {
        const size_t count = Count.Get();
        if (count == 0 || m_LargestItem.Y <= 0.0f)
            return { 0, std::min(count, (size_t)1) };

        const float step = std::max(GetStep(), s_SmallestStep), start = GetScrolled().Y;
        const size_t first = (size_t)std::max(std::floor(start / step) - 1.0f, 0.0f);
        const size_t end = (size_t)std::ceil((start + GetViewSize().Y) / step) + 1;

        return { std::min(first, count), std::min(end, count) };
    }

    Vec2f List::MeasureItems(const Vec2f& view) const {
        Vec2f largest = std::abs(view.X - m_ItemWidth) <= s_SameWidth ? m_LargestItem : Vec2f();
        for (const ListItem* item : GetItems()) {
            const Vec2f size = MeasureWithoutEnd(*item, view);
            largest = { std::max(largest.X, size.X), std::max(largest.Y, size.Y) };
        }

        return largest;
    }

    // All are as high as the highest that was seen, because the others don't exist yet
    Vec2f List::MeasureInside(const Vec2f& view) const {
        const Vec2f largest = MeasureItems(view);
        const float count = (float)Count.Get();

        return { largest.X, largest.Y > 0.0f && count > 0.0f ? count * (largest.Y + Gap) - Gap : 0.0f };
    }

    // When a higher one comes, or the words break at another width, the same item stays at the top
    void List::PlaceInside(const AABB2D& inside) {
        const Vec2f view = GetViewSize();
        const float stepBefore = m_LargestItem.Y > 0.0f ? GetStep() : 0.0f;
        m_LargestItem = MeasureItems(view);
        m_ItemWidth = view.X;
        if (stepBefore > 0.0f && GetStep() != stepBefore && ScrollBy({ 0.0f, GetScrolled().Y * (GetStep() / stepBefore - 1.0f) }))
            AskForParts();

        for (ListItem* item : GetItems()) {
            const float top = inside.Max.Y - (float)item->Index * GetStep();
            PlaceChild(*item, { { inside.Min.X, top - m_LargestItem.Y }, { inside.Min.X + view.X, top } });
        }

        const Range seen = FindSeen();
        for (size_t i = seen.First; i < seen.End; i++) {
            if (!FindItem(i))
                AskForParts();
        }
    }

    // Only here the game is asked, and never in the middle of a layout. How many there are comes first, or it would be asked for one that is gone
    void List::UpdateParts() {
        ScrollArea::UpdateParts();
        Count.Update();
        if (!m_Screen)
            return;

        const Range seen = FindSeen();
        RemoveUnseen(seen);
        if (std::exchange(m_IsOld, false))
            MakeAgain();

        MakeMissing(seen);
        SortItems();
    }

    // Each gets a new row, because the game may have set something on the old one. Who has the focus or is pressed stays that
    void List::MakeAgain() {
        m_ItemWidth = 0.0f;
        for (ListItem* old : GetItems()) {
            const bool isGone = !old->m_Screen;
            if (isGone)
                continue;

            ListItem& item = Add<ListItem>(*this, old->Index);
            item.m_Box = old->m_Box;
            item.m_PlacedIn = old->m_PlacedIn;
            m_Screen->GetFocus().HandOver(*old, item);
            m_Screen->GetMouse().HandOver(*old, item);

            old->Remove();
            ShowItem(item, item.Index);
        }
    }

    void List::RemoveUnseen(const Range& seen) {
        for (ListItem* item : GetItems()) {
            if (!seen.Has(item->Index))
                item->Remove();
        }
    }

    void List::MakeMissing(const Range& seen) {
        for (size_t i = seen.First; i < seen.End && m_Screen; i++) {
            if (!FindItem(i))
                ShowItem(Add<ListItem>(*this, i), i);
        }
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
