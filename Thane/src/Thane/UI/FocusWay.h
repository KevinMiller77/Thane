#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include <Math/AABB2D.h>

#include "Side.h"

namespace Thane {
    class FocusWay {
    public:
        static bool IsSideways(Side side) { return side == Side::Left || side == Side::Right; }
        static Vec2f GetScrollWay(Side side);

        static std::optional<size_t> FindNearest(const AABB2D& from, const std::vector<AABB2D>& all);
        static std::optional<size_t> FindNearestThatWay(const AABB2D& from, Side side, const std::vector<AABB2D>& all);
        static std::optional<size_t> FindStraightAhead(const AABB2D& from, Side side, const std::vector<AABB2D>& all);

        static AABB2D MoveBeforeAll(const AABB2D& box, Side side, const std::vector<AABB2D>& all);
        static bool IsPastView(const AABB2D& box, const AABB2D& view, Side side);
    };
}
