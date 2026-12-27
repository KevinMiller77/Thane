#pragma once

#include <cstddef>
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

        Fields( Count, Gap, ShowsBar, WheelStep, StickSpeed );

        void Refresh();

    protected:
        void UpdateParts() override;
        bool ScrollsAlong(int axis) const override { return axis == Y; }
        Vec2f MeasureInside(const Vec2f& view) const override;
        void PlaceInside(const AABB2D& inside) override;
        bool HasRoomToFill(int axis) const override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<List>(); }

    private:
        struct Range {
            size_t First = 0;
            size_t End = 0;

            bool Has(size_t index) const { return index >= First && index < End; }
        };

        struct SeenHeight {
            float Start = 0.0f;
            float End = 0.0f;
        };

        std::vector<ListItem*> GetItems() const;
        ListItem* FindItem(size_t index) const;
        float GetStep() const { return m_LargestItem.Y + Gap; }
        SeenHeight FindSeenHeight() const;
        Range FindSeen() const;
        Vec2f MeasureItems(const Vec2f& view) const;
        ScrollArea* FindScrolling();
        void KeepInPlace(float stepBefore);
        void PlaceItem(ListItem& item);

        void RemoveUnseen(const Range& seen);
        void MakeAgain();
        void MakeMissing(const Range& seen);
        void SortItems();

        Vec2f m_LargestItem;
        float m_ItemWidth = 0.0f;
        bool m_IsPlacingItem = false;
        bool m_IsOld = false;
    };
}
