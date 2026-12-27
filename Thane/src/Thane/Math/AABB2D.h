#pragma once

#include <algorithm>

#include "Vec2.h"

namespace Thane {
    struct AABB2D {
        Vec2f Min;
        Vec2f Max;

        bool Overlaps(const AABB2D& other) const {
            return Min.X <= other.Max.X && other.Min.X <= Max.X && Min.Y <= other.Max.Y && other.Min.Y <= Max.Y;
        }

        bool Contains(const Vec2f& place) const {
            return place.X >= Min.X && place.X < Max.X && place.Y >= Min.Y && place.Y < Max.Y;
        }

        Vec2f GetSize() const { return Max - Min; }

        AABB2D GetMoved(const Vec2f& offset) const { return { Min + offset, Max + offset }; }
        AABB2D GetGrown(float distance) const { return { Min - Vec2f(distance), Max + Vec2f(distance) }; }

        AABB2D GetUnion(const AABB2D& other) const {
            return {
                { std::min(Min.X, other.Min.X), std::min(Min.Y, other.Min.Y) },
                { std::max(Max.X, other.Max.X), std::max(Max.Y, other.Max.Y) }
            };
        }

        AABB2D GetSharedPart(const AABB2D& other) const {
            Vec2f min = { std::max(Min.X, other.Min.X), std::max(Min.Y, other.Min.Y) };
            Vec2f max = { std::min(Max.X, other.Max.X), std::min(Max.Y, other.Max.Y) };

            return { min, { std::max(min.X, max.X), std::max(min.Y, max.Y) } };
        }
    };
}
