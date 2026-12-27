#include "FocusWay.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace Thane {
    static constexpr float s_AcrossCounts = 2.0f;
    static constexpr float s_Touches = 0.01f;

    static float GetGap(float firstMin, float firstMax, float secondMin, float secondMax) {
        return std::max({ secondMin - firstMax, firstMin - secondMax, 0.0f });
    }

    // Between their edges, and then between their middles, because boxes beside each other can be equally close
    static std::pair<float, float> GetDistance(const AABB2D& first, const AABB2D& second) {
        const float gapX = GetGap(first.Min.X, first.Max.X, second.Min.X, second.Max.X);
        const float gapY = GetGap(first.Min.Y, first.Max.Y, second.Min.Y, second.Max.Y);
        const Vec2f middles = (second.Min + second.Max - first.Min - first.Max) * 0.5f;

        return { std::hypot(gapX, gapY), std::hypot(middles.X, middles.Y) };
    }

    struct SideSpan {
        float Start;
        float End;
    };

    // Turned so that it always goes up in that direction
    static SideSpan GetSpan(const AABB2D& box, Side side) {
        const int axis = FocusWay::IsSideways(side) ? 0 : 1;
        const bool isBackwards = side == Side::Left || side == Side::Bottom;
        return isBackwards ? SideSpan { -box.Max[axis], -box.Min[axis] } : SideSpan { box.Min[axis], box.Max[axis] };
    }

    // Seen from the side, one is at least partly in front of the other. Two rows without a gap only touch
    static bool IsStraightAhead(const AABB2D& from, const AABB2D& to, Side side) {
        const Side across = FocusWay::IsSideways(side) ? Side::Top : Side::Right;
        const SideSpan here = GetSpan(from, across), there = GetSpan(to, across);
        return std::min(here.End, there.End) - std::max(here.Start, there.Start) > s_Touches;
    }

    // Beside the straight way counts more. Of those that overlap or touch, as cards in a hand do, the one that begins first. Nothing if it isn't in that direction
    static std::optional<std::tuple<float, float, float>> GetDistanceThatWay(const AABB2D& from, const AABB2D& to, Side side) {
        const SideSpan here = GetSpan(from, side), there = GetSpan(to, side);
        const Side across = FocusWay::IsSideways(side) ? Side::Top : Side::Right;
        const SideSpan hereAcross = GetSpan(from, across), thereAcross = GetSpan(to, across);

        const float toMiddle = ((there.Start - here.Start) + (there.End - here.End)) * 0.5f;
        const bool overlaps = there.Start < here.End - s_Touches;
        if (toMiddle <= 0.0f || (overlaps && !IsStraightAhead(from, to, side)))
            return std::nullopt;

        const bool hasGap = there.Start > here.End + s_Touches;
        const float gapAcross = GetGap(hereAcross.Start, hereAcross.End, thereAcross.Start, thereAcross.End);
        const float betweenMiddles = std::abs(thereAcross.Start + thereAcross.End - hereAcross.Start - hereAcross.End) * 0.5f;

        return std::tuple { std::max(there.Start - here.End, 0.0f) + gapAcross * s_AcrossCounts, hasGap ? 0.0f : there.Start - here.Start, betweenMiddles };
    }

    static std::optional<size_t> FindThatWay(const AABB2D& from, Side side, const std::vector<AABB2D>& all, bool onlyStraightAhead) {
        std::optional<size_t> nearest;
        std::optional<std::tuple<float, float, float>> shortest;
        for (size_t i = 0; i < all.size(); i++) {
            const auto distance = GetDistanceThatWay(from, all[i], side);
            if (!distance || (shortest && *shortest <= *distance) || (onlyStraightAhead && !IsStraightAhead(from, all[i], side)))
                continue;

            nearest = i;
            shortest = distance;
        }

        return nearest;
    }

    // As an area counts, with down as plus
    Vec2f FocusWay::GetScrollWay(Side side) {
        const float way = side == Side::Right || side == Side::Bottom ? 1.0f : -1.0f;
        return IsSideways(side) ? Vec2f(way, 0.0f) : Vec2f(0.0f, way);
    }

    std::optional<size_t> FocusWay::FindNearest(const AABB2D& from, const std::vector<AABB2D>& all) {
        if (all.empty())
            return std::nullopt;

        const auto nearest = std::min_element(all.begin(), all.end(), [&](const AABB2D& first, const AABB2D& second) {
            return GetDistance(from, first) < GetDistance(from, second);
        });
        return (size_t)(nearest - all.begin());
    }

    std::optional<size_t> FocusWay::FindNearestThatWay(const AABB2D& from, Side side, const std::vector<AABB2D>& all) {
        return FindThatWay(from, side, all, false);
    }

    std::optional<size_t> FocusWay::FindStraightAhead(const AABB2D& from, Side side, const std::vector<AABB2D>& all) {
        return FindThatWay(from, side, all, true);
    }

    // To the other end, for a way that goes around. From there the first one straight ahead is the next
    AABB2D FocusWay::MoveBeforeAll(const AABB2D& box, Side side, const std::vector<AABB2D>& all) {
        AABB2D around = box;
        for (const AABB2D& one : all)
            around = around.GetUnion(one);

        const float distance = GetSpan(around, side).Start - GetSpan(box, side).End;
        const float moved = side == Side::Left || side == Side::Bottom ? -distance : distance;
        return box.GetMoved(IsSideways(side) ? Vec2f(moved, 0.0f) : Vec2f(0.0f, moved));
    }

    // Scrolled out of the view on the side the way leads to
    bool FocusWay::IsPastView(const AABB2D& box, const AABB2D& view, Side side) {
        return GetSpan(box, side).Start >= GetSpan(view, side).End;
    }
}
