#pragma once

#include <Math/AABB2D.h>

namespace Thane {
    enum class Place {
        TopLeft, Top, TopRight,
        Left, Center, Right,
        BottomLeft, Bottom, BottomRight
    };

    AABB2D PlaceInBox(const AABB2D& box, const Vec2f& size, Place place);
}
