#include <doctest/doctest.h>

#include <optional>
#include <vector>

#include <Thane.h>
#include <UI/FocusWay.h>

using namespace Thane;

static AABB2D MakeBox(float left, float bottom, float width = 100.0f, float height = 50.0f) {
    return { { left, bottom }, { left + width, bottom + height } };
}

TEST_SUITE("The way from box to box") {
    TEST_CASE("Without any box, or with none that way, there is no next one") {
        const AABB2D from = MakeBox(0.0f, 0.0f);
        CHECK_FALSE(FocusWay::FindNearest(from, {}));
        for (Side side : { Side::Left, Side::Right, Side::Top, Side::Bottom }) {
            CHECK_FALSE(FocusWay::FindNearestThatWay(from, side, {}));
            CHECK_FALSE(FocusWay::FindNearestThatWay(from, side, { from }));
        }
        CHECK_FALSE(FocusWay::FindNearestThatWay(from, Side::Left, { MakeBox(200.0f, 0.0f) }));
    }

    TEST_CASE("The nearest counts from edge to edge, and then from middle to middle") {
        const AABB2D from = MakeBox(0.0f, 0.0f);
        CHECK(FocusWay::FindNearest(from, { MakeBox(300.0f, 0.0f), MakeBox(0.0f, 100.0f) }) == 1);
        CHECK(FocusWay::FindNearest(from, { MakeBox(100.0f, 0.0f, 400.0f), MakeBox(100.0f, 0.0f) }) == 1);
    }

    TEST_CASE("Beside the straight way counts more, and only what is ahead is straight ahead") {
        const AABB2D from = MakeBox(0.0f, 0.0f);
        const std::vector<AABB2D> all = { MakeBox(120.0f, 100.0f), MakeBox(180.0f, 0.0f) };
        CHECK(FocusWay::FindNearestThatWay(from, Side::Right, all) == 1);
        CHECK(FocusWay::FindNearestThatWay(from, Side::Top, all) == 0);
        CHECK_FALSE(FocusWay::FindStraightAhead(from, Side::Top, all));
    }

    TEST_CASE("At the other end it stands before all of them") {
        const AABB2D from = MakeBox(200.0f, 0.0f);
        const std::vector<AABB2D> all = { MakeBox(0.0f, 0.0f), MakeBox(100.0f, 0.0f), from };
        const AABB2D before = FocusWay::MoveBeforeAll(from, Side::Right, all);
        CHECK(before.Max.X == 0.0f);
        CHECK(FocusWay::FindStraightAhead(before, Side::Right, all) == 0);
    }

    TEST_CASE("Past the view only on the side it goes to") {
        const AABB2D view = MakeBox(0.0f, 0.0f, 100.0f, 100.0f), below = MakeBox(0.0f, -50.0f);
        CHECK(FocusWay::IsPastView(below, view, Side::Bottom));
        CHECK_FALSE(FocusWay::IsPastView(below, view, Side::Top));
        CHECK_FALSE(FocusWay::IsPastView(MakeBox(0.0f, -49.0f), view, Side::Bottom));
    }
}
