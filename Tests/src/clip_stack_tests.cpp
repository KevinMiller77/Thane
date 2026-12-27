#include <doctest/doctest.h>

#include <Graphics/ClipStack.h>

#include <cmath>
#include <limits>

using namespace Thane;

namespace {
    const Mat4f s_Window = Mat4f::orthographic(0.0f, 800.0f, 600.0f, 0.0f, -1.0f, 1.0f);

    Recti CutWindow(const AABB2D& area, const Vec2i& pixels) {
        return ClipStack::ToPixels(ClipStack::ProjectToTarget(area, s_Window), pixels);
    }
}

TEST_SUITE("ClipStack") {
    TEST_CASE("An area in window points is cut at the real pixels of the target") {
        AABB2D area = { { 100.0f, 50.0f }, { 300.0f, 200.0f } };

        CHECK(CutWindow(area, { 800, 600 }) == Recti { 100, 50, 200, 150 });
        CHECK(CutWindow(area, { 1600, 1200 }) == Recti { 200, 100, 400, 300 });
        CHECK(CutWindow(area, { 400, 300 }) == Recti { 50, 25, 100, 75 });
    }

    TEST_CASE("An area in world units follows the camera") {
        Mat4f view = Mat4f::translation({ -10.0f, 5.0f, 0.0f });
        Mat4f viewProj = Mat4f::orthographic(-4.0f, 4.0f, 3.0f, -3.0f, -1.0f, 1.0f) * view;
        AABB2D part = ClipStack::ProjectToTarget({ { 10.0f, -5.0f }, { 12.0f, -2.0f } }, viewProj);

        CHECK(ClipStack::ToPixels(part, { 800, 600 }) == Recti { 400, 300, 200, 300 });
    }

    TEST_CASE("A turned area gets the upright box around it") {
        float side = std::sqrt(0.5f);
        Mat4f turned(1.0f);
        turned[0][0] = side;
        turned[0][1] = -side;
        turned[1][0] = side;
        turned[1][1] = side;

        AABB2D part = ClipStack::ProjectToTarget({ { 0.0f, 0.0f }, { 0.5f, 0.5f } }, turned);
        CHECK(ClipStack::ToPixels(part, { 1000, 1000 }) == Recti { 323, 500, 354, 354 });
    }

    TEST_CASE("Farther from a 3D camera an area is smaller") {
        AABB2D area = { { -1.0f, 0.0f }, { 1.0f, 1.0f } };
        auto seenFrom = [&](float distance) {
            Mat4f viewProj = Mat4f::perspective(90.0f, 1.0f, 0.1f, 100.0f) * Mat4f::translation({ 0.0f, 0.0f, -distance });
            return ClipStack::ToPixels(ClipStack::ProjectToTarget(area, viewProj), { 800, 800 });
        };

        CHECK(seenFrom(2.0f) == Recti { 200, 400, 400, 200 });
        CHECK(seenFrom(4.0f) == Recti { 300, 400, 200, 100 });
    }

    TEST_CASE("A side without an end cuts only at the others") {
        constexpr float Endless = std::numeric_limits<float>::infinity();

        CHECK(CutWindow({ { -Endless, 100.0f }, { Endless, 200.0f } }, { 800, 600 }) == Recti { 0, 100, 800, 100 });
        CHECK(CutWindow({ { 300.0f, -Endless }, { Endless, Endless } }, { 800, 600 }) == Recti { 300, 0, 500, 600 });
    }

    TEST_CASE("What sticks out of the target is no part of the cut") {
        CHECK(CutWindow({ { -100.0f, -100.0f }, { 50.0f, 60.0f } }, { 800, 600 }) == Recti { 0, 0, 50, 60 });
        CHECK(CutWindow({ { 700.0f, 500.0f }, { 5000.0f, 5000.0f } }, { 800, 600 }) == Recti { 700, 500, 100, 100 });
    }

    TEST_CASE("Beside the target, or without a size, nothing is left") {
        auto isNothing = [](const AABB2D& area) {
            Recti pixels = CutWindow(area, { 800, 600 });
            CHECK(pixels.Left <= 800);
            CHECK(pixels.Bottom <= 600);

            return pixels.Width == 0 || pixels.Height == 0;
        };

        CHECK(isNothing({ { 900.0f, 0.0f }, { 950.0f, 100.0f } }));
        CHECK(isNothing({ { 0.0f, 700.0f }, { 100.0f, 800.0f } }));
        CHECK(isNothing({ { -50.0f, 0.0f }, { -10.0f, 100.0f } }));
        CHECK(isNothing({ { 100.0f, 100.0f }, { 100.0f, 200.0f } }));
        CHECK(isNothing({ { 300.0f, 100.0f }, { 200.0f, 200.0f } }));
    }

    TEST_CASE("Two areas side by side share no pixel and leave none out") {
        Recti left = CutWindow({ { 0.0f, 0.0f }, { 33.3f, 10.0f } }, { 1000, 600 });
        Recti right = CutWindow({ { 33.3f, 0.0f }, { 70.0f, 10.0f } }, { 1000, 600 });

        CHECK(left.Left + left.Width == right.Left);
    }

    TEST_CASE("One inside another cuts at both, and the outer one is back after it") {
        ClipStack clips;
        CHECK_FALSE(clips.GetCurrent());

        clips.Push({ { 0.0f, 0.2f }, { 0.5f, 1.0f } });
        clips.Push({ { 0.25f, 0.0f }, { 1.0f, 0.5f } });
        REQUIRE(clips.GetCurrent());
        CHECK(clips.GetCurrent()->Min == Vec2f(0.25f, 0.2f));
        CHECK(clips.GetCurrent()->Max == Vec2f(0.5f, 0.5f));

        CHECK(clips.Pop());
        CHECK(clips.GetCurrent()->Max == Vec2f(0.5f, 1.0f));

        CHECK(clips.Pop());
        CHECK_FALSE(clips.GetCurrent());
        CHECK_FALSE(clips.Pop());
    }

    TEST_CASE("Two areas that don't touch leave nothing, also for a third inside them") {
        ClipStack clips;
        clips.Push({ { 0.0f, 0.0f }, { 0.2f, 0.2f } });
        clips.Push({ { 0.5f, 0.5f }, { 0.9f, 0.9f } });
        clips.Push({ { 0.0f, 0.0f }, { 1.0f, 1.0f } });

        Recti pixels = ClipStack::ToPixels(*clips.GetCurrent(), { 100, 100 });
        CHECK(pixels.Width == 0);
        CHECK(pixels.Height == 0);
    }

    TEST_CASE("An area that reaches behind the camera isn't cut") {
        Mat4f viewProj(1.0f);
        SUBCASE("All of it") { viewProj[3][3] = -1.0f; }
        SUBCASE("Its right side") { viewProj[3][0] = -20.0f; }
        SUBCASE("Its upper side") { viewProj[3][1] = -20.0f; }

        CHECK(ClipStack::ToPixels(ClipStack::ProjectToTarget({ { 0.0f, 0.0f }, { 0.1f, 0.1f } }, viewProj), { 100, 100 }) == Recti { 0, 0, 100, 100 });
    }
}
