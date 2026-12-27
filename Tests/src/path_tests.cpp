#include <doctest/doctest.h>

#include <cmath>

#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    const Vec3f A = { 0.0f, 0.0f, 0.0f };
    const Vec3f B = { 4.0f, 0.0f, 0.0f };
    const Vec3f C = { 4.0f, 3.0f, 0.0f };

    void CheckSame(const Vec3f& found, const Vec3f& expected) {
        CAPTURE(found.X);
        CAPTURE(found.Y);
        CAPTURE(found.Z);
        CHECK(Vec3f::Magnitude(found - expected) == doctest::Approx(0.0f).epsilon(0.0001));
    }
}

TEST_SUITE("Path") {
    TEST_CASE("A place on it is given by the distance along the line") {
        Path path({ A, B, C });
        CHECK(path.GetLength() == doctest::Approx(7.0f));

        CheckSame(path.GetPoint(1.0f), { 1.0f, 0.0f, 0.0f });
        CheckSame(path.GetPoint(5.0f), { 4.0f, 1.0f, 0.0f });
        CheckSame(path.GetDirection(1.0f), { 1.0f, 0.0f, 0.0f });
        CheckSame(path.GetDirection(5.0f), { 0.0f, 1.0f, 0.0f });
    }

    TEST_CASE("An open path stops exactly at both ends") {
        Path path({ { 0.1f, 0.7f, 0.0f }, { 0.3f, 1.3f, 5.0f } });
        CHECK(path.GetPoint(-1.0f) == path.GetPoints().front());
        CHECK(path.GetPoint(path.GetLength()) == path.GetPoints().back());
        CHECK(path.GetPoint(100.0f) == path.GetPoints().back());
        CHECK(path.GetDirection(100.0f) == path.GetDirection(0.0f));
    }

    TEST_CASE("A closed path leads back to its start and goes round") {
        Path path({ A, B, C }, { .IsClosed = true });
        CHECK(path.GetLength() == doctest::Approx(12.0f));

        CheckSame(path.GetPoint(9.5f), { 2.0f, 1.5f, 0.0f });
        CheckSame(path.GetPoint(12.0f), A);
        CheckSame(path.GetPoint(25.0f), { 1.0f, 0.0f, 0.0f });
        CheckSame(path.GetPoint(-2.5f), { 2.0f, 1.5f, 0.0f });
        CheckSame(path.GetDirection(-2.5f), { -0.8f, -0.6f, 0.0f });
    }

    TEST_CASE("Height counts too") {
        Path path({ A, { 0.0f, 3.0f, 4.0f } });
        CHECK(path.GetLength() == doctest::Approx(5.0f));
        CheckSame(path.GetPoint(2.5f), { 0.0f, 1.5f, 2.0f });
    }

    TEST_CASE("The closest distance is that of the nearest place on the line") {
        Path path({ A, B, C });
        CHECK(path.GetClosestDistance({ 1.0f, -2.0f, 0.0f }) == doctest::Approx(1.0f));
        CHECK(path.GetClosestDistance({ 9.0f, 1.0f, 0.0f }) == doctest::Approx(5.0f));
        CHECK(path.GetClosestDistance({ -3.0f, -3.0f, 0.0f }) == 0.0f);
        CHECK(path.GetClosestDistance({ 9.0f, 9.0f, 0.0f }) == path.GetLength());

        Path closed({ A, B, C }, { .IsClosed = true });
        CHECK(closed.GetClosestDistance({ 2.0f, 1.5f, 0.0f }) == doctest::Approx(9.5f));
    }

    TEST_CASE("Where two lines cross, the distance says which one it is") {
        Path path({ { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } });
        CheckSame(path.GetPoint(1.0f), A);
        CheckSame(path.GetPoint(5.0f), A);
        CheckSame(path.GetDirection(1.0f), { 1.0f, 0.0f, 0.0f });
        CheckSame(path.GetDirection(5.0f), { 0.0f, -1.0f, 0.0f });
    }

    TEST_CASE("Two equal points in a row are one") {
        for (bool isClosed : { false, true }) {
            CAPTURE(isClosed);
            Path once({ A, B, C }, { .IsClosed = isClosed });
            Path twice({ A, A, B, B, B, C, C }, { .IsClosed = isClosed });
            CHECK(twice.GetLength() == once.GetLength());
            CHECK(twice.GetDirection(4.0f) == once.GetDirection(4.0f));
        }

        Path backAtStart({ A, B, C, A }, { .IsClosed = true });
        CHECK(backAtStart.GetLength() == doctest::Approx(12.0f));

        CheckSame(Path({ A, B, C, C }).GetDirection(7.0f), { 0.0f, 1.0f, 0.0f });
        CHECK(Path({ A, A, B }).GetDirection(0.0f) == Path({ A, B }).GetDirection(0.0f));
    }

    TEST_CASE("A circle that ends a tiny bit beside its start is closed there") {
        std::vector<Vec3f> points;
        for (int i = 0; i <= 8; i++)
            points.push_back({ std::cos((float)i * MATH_PI / 4.0f), std::sin((float)i * MATH_PI / 4.0f), 0.0f });
        REQUIRE(points.front() != points.back());

        std::vector<Vec3f> withoutLast(points.begin(), points.end() - 1);
        Path path(points, { .IsClosed = true }), expected(withoutLast, { .IsClosed = true });
        CHECK(path.GetLength() == expected.GetLength());
        CHECK(path.GetDirection(-0.0000001f) == expected.GetDirection(-0.0000001f));
    }

    TEST_CASE("One point is a place") {
        ErrorLog errors;
        for (bool isClosed : { false, true }) {
            CAPTURE(isClosed);
            Path place({ C, C }, { .IsClosed = isClosed });
            CHECK(place.GetLength() == 0.0f);
            CHECK(place.GetPoint(3.0f) == C);
            CHECK(place.GetDirection(3.0f) == Vec3f());
            CHECK(place.GetClosestDistance(A) == 0.0f);
        }
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("Something that isn't a number is an error and gives the start") {
        for (bool isClosed : { false, true }) {
            CAPTURE(isClosed);
            ErrorLog errors;
            Path path({ A, B, C }, { .IsClosed = isClosed });
            CHECK(path.GetPoint(NAN) == A);
            CHECK(path.GetDirection(NAN) == path.GetDirection(0.0f));
            CHECK(path.GetClosestDistance({ 0.0f, NAN, 0.0f }) == 0.0f);
            CHECK(path.GetPoint(INFINITY) == (isClosed ? A : C));
            CHECK(path.GetPoint(-INFINITY) == A);
            CHECK(errors.Errors.size() == 1);
        }

        ErrorLog errors;
        CHECK(Path({ A, { 1.0f, NAN, 0.0f }, C }).GetPoints().empty());
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("Many short pieces don't make a long path longer") {
        std::vector<Vec3f> points;
        for (int i = 0; i <= 100000; i++)
            points.push_back({ (float)i, (float)(i % 2) * 0.1f, 0.0f });

        CHECK(Path(points).GetLength() == doctest::Approx(100000.0 * std::sqrt(1.01)).epsilon(0.0000002));
    }

    TEST_CASE("A path without points is an error once, where it is used") {
        ErrorLog errors;
        Path path;
        CHECK(path.GetLength() == 0.0f);
        CHECK(errors.Errors.empty());

        CHECK(path.GetPoint(1.0f) == Vec3f());
        CHECK(path.GetDirection(1.0f) == Vec3f());
        CHECK(path.GetClosestDistance(B) == 0.0f);
        CHECK(errors.Errors.size() == 1);
    }
}
