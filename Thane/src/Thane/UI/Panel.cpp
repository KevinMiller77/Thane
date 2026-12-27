#include "Panel.h"

#include <algorithm>

namespace Thane {
    Vec2f Panel::GetRoomInside(const Vec2f& room) const {
        return { std::max(room.X - Padding.X * 2.0f, 0.0f), std::max(room.Y - Padding.Y * 2.0f, 0.0f) };
    }

    AABB2D Panel::GetBoxInside(const AABB2D& box) const {
        return PlaceInBox(box, GetRoomInside(box.Max - box.Min), Place::Center);
    }

    Vec2f Panel::GetContentSize(const Vec2f& room) const {
        return Widget::GetContentSize(GetRoomInside(room)) + Padding * 2.0f;
    }

    void Panel::PlaceChildren(const AABB2D& box) {
        Widget::PlaceChildren(GetBoxInside(box));
    }
}
