#include "Grid.h"

#include <algorithm>
#include <cmath>

#include "ShareRoom.h"

namespace Thane {
    static constexpr float s_FitTolerance = 0.001f;

    bool Grid::HasRoomToFill(int axis) const {
        return Panel::HasRoomToFill(axis) || (axis == X && CellWidth > 0.0f);
    }

    size_t Grid::CountColumns(size_t children, float width) const {
        if (CellWidth <= 0.0f)
            return std::max(Columns, 1u);

        const float fitting = std::floor((width + Gap) / (CellWidth + Gap) + s_FitTolerance);
        return (size_t)std::clamp(fitting, 1.0f, (float)std::max(children, (size_t)1));
    }

    // Each row is at least as high as its highest child. Rows with a child that fills share the height that is left
    std::vector<float> Grid::FindRowHeights(const std::vector<Widget*>& children, const Cells& cells, float height) const {
        const size_t count = (children.size() + cells.Columns - 1) / cells.Columns;
        std::vector<RoomShare> rows(count, { .Shares = 0.0f, .Largest = 0.0f });

        for (size_t i = 0; i < children.size(); i++) {
            const Widget& child = *children[i];
            RoomShare& row = rows[i / cells.Columns];

            const Size wanted = GetUsableSize(child, Y);
            if (wanted.Kind == SizeKind::Fill) {
                row.Shares = std::max(row.Shares, wanted.Amount);
                row.Smallest = std::max(row.Smallest, GetSmallest(child, Y));
                row.Largest = std::max(row.Largest, GetLargest(child, Y));
            } else {
                row.Smallest = std::max(row.Smallest, MeasureChild(child, { cells.Width, height }).Y);
            }
        }

        ShareRoom(rows, height - GetGaps(count));

        std::vector<float> heights;
        for (const RoomShare& row : rows)
            heights.push_back(row.Size);

        return heights;
    }

    Grid::Cells Grid::FindCells(const std::vector<Widget*>& children, const Vec2f& room, bool isWidthKnown) const {
        Cells cells;
        cells.Columns = CountColumns(children.size(), room.X);

        const float shared = std::max(room.X - GetGaps(cells.Columns), 0.0f) / (float)cells.Columns;
        if (CellWidth > 0.0f) {
            cells.Width = CellWidth;
        } else if (isWidthKnown) {
            cells.Width = shared;
        } else {
            for (const Widget* child : children)
                cells.Width = std::max(cells.Width, MeasureChild(*child, { shared, room.Y }).X);
        }

        cells.RowHeights = FindRowHeights(children, cells, room.Y);
        return cells;
    }

    Vec2f Grid::GetContentSize(const Vec2f& room) const {
        const std::vector<Widget*> children = GetShownChildren();
        if (children.empty())
            return Padding * 2.0f;

        const Cells cells = FindCells(children, GetRoomInside(room), Panel::HasRoomToFill(X));

        Vec2f content;
        content.X = cells.Width * (float)cells.Columns + GetGaps(cells.Columns);
        content.Y = GetGaps(cells.RowHeights.size());
        for (float height : cells.RowHeights)
            content.Y += height;

        return content + Padding * 2.0f;
    }

    void Grid::PlaceChildren(const AABB2D& box) {
        const AABB2D inside = GetBoxInside(box);
        const std::vector<Widget*> children = GetShownChildren();
        const Cells cells = FindCells(children, inside.Max - inside.Min, true);

        float top = inside.Max.Y;
        for (size_t i = 0; i < children.size(); i++) {
            const size_t column = i % cells.Columns;
            const float height = cells.RowHeights[i / cells.Columns];
            if (column == 0 && i > 0)
                top -= cells.RowHeights[i / cells.Columns - 1] + Gap;

            const Vec2f corner = { inside.Min.X + (float)column * (cells.Width + Gap), top - height };
            const Vec2f cell = { cells.Width, height };
            PlaceChild(*children[i], PlaceInBox({ corner, corner + cell }, MeasureChild(*children[i], cell), children[i]->Place));
        }
    }
}
