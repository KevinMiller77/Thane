#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

#include "Panel.h"

namespace Thane {
    class Grid : public Panel {
    public:
        uint32_t Columns = 1;
        float CellWidth = 0.0f;
        float Gap = 0.0f;

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;
        bool HasRoomToFill(const Widget& child, int axis) const override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Grid>(); }

    private:
        struct Cells {
            size_t Columns = 1;
            float Width = 0.0f;
            std::vector<float> RowHeights;
        };

        Cells FindCells(const std::vector<Widget*>& children, const Vec2f& room, bool isWidthKnown) const;
        float GetGaps(size_t count) const { return count > 1 ? Gap * (float)(count - 1) : 0.0f; }
        size_t CountColumns(size_t children, float width) const;
        bool FillsRow(const std::vector<Widget*>& children, size_t index, size_t columns) const;
        std::vector<float> FindRowHeights(const std::vector<Widget*>& children, const Cells& cells, float height) const;

        std::unordered_set<const Widget*> m_FillingRow;
    };
}
