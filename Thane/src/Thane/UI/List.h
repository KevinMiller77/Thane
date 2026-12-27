#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "Row.h"
#include "ScrollArea.h"

namespace Thane {
    class ListItem;

    class List : public ScrollArea {
    public:
        Live<size_t> Count;
        float Gap = 0.0f;

        OwnedFunction<void(Row& row, size_t index)> ShowItem;
        OwnedFunction<void(size_t index)> OnChoose;
        OwnedFunction<void(size_t index)> OnFocus;

        Fields( Count, Gap, ShowsBar, WheelStep, StickSpeed );

        void Refresh();

    protected:
        void UpdateParts() override;
        bool ScrollsAlong(int axis) const override { return axis == Y; }
        bool ScrollsForKeys() const override { return false; }
        bool StandsForItems() const override { return Count.Get() > 0 && m_AllOffOf != Count.Get(); }
        Widget* FindInOrder(const Widget* after, bool isForward) override;
        Widget* FindNearestItem(const AABB2D& box) override;
        void AskAgain() override { m_AllOffOf.reset(); }
        Vec2f MeasureInside(const Vec2f& view) const override;
        void PlaceInside(const AABB2D& inside) override;
        bool HasRoomToFill(int axis) const override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<List>(); }

    private:
        struct Range {
            size_t First = 0;
            size_t End = 0;
        };

        struct SeenHeight {
            float Start = 0.0f;
            float End = 0.0f;
        };

        std::vector<ListItem*> GetItems() const;
        ListItem* FindItem(size_t index) const;
        std::optional<size_t> FindFocused() const;
        std::vector<size_t> ListNeeded() const;
        float GetStep() const { return m_LargestItem.Y + Gap; }
        SeenHeight FindSeenHeight() const;
        Range FindSeen() const;
        Vec2f MeasureItems(const Vec2f& view) const;
        ScrollArea* FindScrolling();
        void KeepInPlace(float stepBefore);
        void PlaceItem(ListItem& item);

        void RemoveOthers(const std::vector<size_t>& needed);
        void MakeAgain();
        void MakeMissing(const std::vector<size_t>& needed);
        ListItem* MakeForKeys(size_t index);
        void DeleteAtOnce(ListItem& item);
        void SortItems();
        void TellFocus();

        Vec2f m_LargestItem;
        float m_ItemWidth = 0.0f;
        bool m_IsPlacingItem = false;
        bool m_IsOld = false;
        std::optional<size_t> m_Highlighted;
        std::optional<size_t> m_AllOffOf;
    };
}
