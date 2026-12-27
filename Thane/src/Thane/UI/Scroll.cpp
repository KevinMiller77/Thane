#include "Scroll.h"

#include <algorithm>

namespace Thane {
    bool Scroll::ScrollsAlong(int axis) const {
        return Direction == ScrollDirection::Both || Direction == (axis == X ? ScrollDirection::Horizontal : ScrollDirection::Vertical);
    }

    Vec2f Scroll::MeasureInside(const Vec2f& view) const {
        Vec2f inside;
        for (const Widget* child : GetShownChildren()) {
            const Vec2f size = MeasureWithoutEnd(*child, view);
            inside = { std::max(inside.X, size.X), std::max(inside.Y, size.Y) };
        }

        return inside;
    }

    void Scroll::PlaceInside(const AABB2D& inside) {
        for (Widget* child : GetShownChildren()) {
            const Vec2f size = MeasureWithoutEnd(*child, GetViewSize());
            PlaceChild(*child, PlaceInBox(inside, size, Thane::Place::TopLeft));
        }
    }
}
