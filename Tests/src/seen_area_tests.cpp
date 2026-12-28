#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    const Vec3f HalfRight(0.5f, 0.0f, 0.0f), HalfUp(0.0f, 0.5f, 0.0f);
    const Vec3f ToRight(1.0f, 0.0f, 0.0f), ToUp(0.0f, 1.0f, 0.0f);

    Mat4f ViewFrom(const Mat4f& camera) {
        return Mat4f::orthographic(-5.0f, 5.0f, 5.0f, -5.0f, -1.0f, 1.0f) * camera.invertMatrix();
    }

    bool CanSeeAt(const SeenArea2D& seen, float x, float y) {
        return seen.CanSee({ x, y, 0.0f }, HalfRight, HalfUp);
    }
}

TEST_SUITE("What a camera sees") {
    TEST_CASE("A box counts with a margin as large as itself") {
        const SeenArea2D seen(ViewFrom(Mat4f::translation({ 100.0f, 0.0f, 0.0f })));

        CHECK(CanSeeAt(seen, 100.0f, 0.0f));
        CHECK(CanSeeAt(seen, 106.4f, -6.4f));
        CHECK_FALSE(CanSeeAt(seen, 106.6f, 0.0f));
        CHECK_FALSE(CanSeeAt(seen, 100.0f, 6.6f));
        CHECK_FALSE(CanSeeAt(seen, 0.0f, 0.0f));
    }

    TEST_CASE("However a camera is turned and scaled, it sees what is near and not what is far") {
        for (int i = 0; i < 2000; i++) {
            CAPTURE(i);
            const float scale = 0.3f + (float)(i % 37) * 0.07f;
            const Mat4f camera = Mat4f::translation({ 3.0f, 4.0f, 0.0f }) * Mat4f::rotation({ 0.0f, 0.0f, (float)i * 0.0031f }) * Mat4f::scale({ scale, scale, 1.0f });

            const SeenArea2D seen(ViewFrom(camera));
            REQUIRE(CanSeeAt(seen, 3.0f, 4.0f));
            REQUIRE_FALSE(CanSeeAt(seen, 50.0f, 4.0f));
            REQUIRE_FALSE(CanSeeAt(seen, 3.0f, -50.0f));
        }
    }

    TEST_CASE("With perspective it sees everything, and can't count") {
        const SeenArea2D seen(Mat4f::perspective(60.0f, 1.0f, 0.1f, 100.0f));

        CHECK(CanSeeAt(seen, 5000.0f, 0.0f));
        CHECK_FALSE(seen.CountIn({}, ToRight, ToUp));
    }

    TEST_CASE("It counts in steps of any size and direction") {
        const SeenArea2D seen(ViewFrom(Mat4f(1.0f)));

        const std::optional<AABB2D> upright = seen.CountIn({ -10.0f, 10.0f, 0.0f }, ToRight * 2.0f, ToUp * -1.0f);
        REQUIRE(upright);
        CHECK(upright->Min.X == doctest::Approx(2.5f));
        CHECK(upright->Max.X == doctest::Approx(7.5f));
        CHECK(upright->Min.Y == doctest::Approx(5.0f));
        CHECK(upright->Max.Y == doctest::Approx(15.0f));

        const std::optional<AABB2D> turned = seen.CountIn({}, { 1.0f, 1.0f, 0.0f }, { -1.0f, 1.0f, 0.0f });
        REQUIRE(turned);
        CHECK(turned->Min.X == doctest::Approx(-5.0f));
        CHECK(turned->Max.X == doctest::Approx(5.0f));
        CHECK(turned->Min.Y == doctest::Approx(-5.0f));
        CHECK(turned->Max.Y == doctest::Approx(5.0f));

        CHECK_FALSE(seen.CountIn({}, ToRight, ToRight));
        CHECK_FALSE(seen.CountIn({}, ToRight, Vec3f(0.0f)));
    }
}
