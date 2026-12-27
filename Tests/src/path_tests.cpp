#include <doctest/doctest.h>

#include <algorithm>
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

    TEST_CASE("A curved path goes through every point, without a corner and at an even speed") {
        const std::vector<Vec3f> points = { A, { 1.0f, 0.0f, 0.0f }, { 1.2f, 0.3f, 0.0f }, { 1.0f, 8.0f, 2.0f }, { 9.0f, 8.0f, 0.0f }, { 9.0f, 7.5f, 0.0f } };

        for (bool isClosed : { false, true }) {
            CAPTURE(isClosed);
            Path path(points, { .IsCurved = true, .IsClosed = isClosed });
            for (const Vec3f& point : points)
                CheckSame(path.GetPoint(path.GetClosestDistance(point)), point);

            constexpr int Steps = 2000;
            float step = path.GetLength() / (float)Steps;
            for (int i = 0; i < Steps; i++) {
                CAPTURE(i);
                float distance = step * (float)i;
                float moved = Vec3f::Magnitude(path.GetPoint(distance + step) - path.GetPoint(distance));
                REQUIRE(moved == doctest::Approx(step).epsilon(0.01));
                REQUIRE(Vec3f::Dot(path.GetDirection(distance), path.GetDirection(distance + step)) > 0.95f);
            }
        }
    }

    TEST_CASE("A curved path that is closed has no corner where it starts") {
        Path path({ { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } }, { .IsCurved = true, .IsClosed = true });
        CheckSame(path.GetDirection(0.0f), { 0.0f, 1.0f, 0.0f });
        CheckSame(path.GetDirection(path.GetLength() * 0.5f), { 0.0f, -1.0f, 0.0f });

        constexpr int Steps = 1000;
        float step = path.GetLength() / (float)Steps;
        float largestTurn = 0.0f, largestMiss = 0.0f;
        for (int i = 0; i < Steps; i++) {
            Vec3f direction = path.GetDirection(step * (float)i);
            Vec3f moved = path.GetPoint(step * ((float)i + 0.5f)) - path.GetPoint(step * ((float)i - 0.5f));
            largestTurn = std::fmax(largestTurn, Vec3f::Magnitude(path.GetDirection(step * (float)(i + 1)) - direction));
            largestMiss = std::fmax(largestMiss, Vec3f::Magnitude(Vec3f::Normalize(moved) - direction));
        }
        CHECK(largestTurn < 0.03f);
        CHECK(largestMiss < 0.03f);
    }

    TEST_CASE("A curved path without a bend is a straight line") {
        for (const Path& path : { Path({ A, B }, { .IsCurved = true }), Path({ A, { 1.0f, 0.0f, 0.0f }, B }, { .IsCurved = true }) }) {
            CHECK(path.GetLength() == doctest::Approx(4.0f));
            CheckSame(path.GetPoint(3.0f), { 3.0f, 0.0f, 0.0f });
            CheckSame(path.GetDirection(3.0f), { 1.0f, 0.0f, 0.0f });
        }
    }

    TEST_CASE("A curved path can turn back at once") {
        for (const Path& path : { Path({ A, B, A }, { .IsCurved = true }), Path({ A, B }, { .IsCurved = true, .IsClosed = true }) }) {
            CHECK(path.GetLength() == doctest::Approx(8.0f));
            CheckSame(path.GetPoint(4.0f), B);
            CheckSame(path.GetDirection(3.9f), { 1.0f, 0.0f, 0.0f });
            CheckSame(path.GetDirection(4.1f), { -1.0f, 0.0f, 0.0f });
        }
    }

    TEST_CASE("The size of a curved path doesn't change its form") {
        const std::vector<Vec3f> points = { A, B, C, { 0.0f, 9.0f, 0.0f } };
        std::vector<Vec3f> enlarged;
        for (const Vec3f& point : points)
            enlarged.push_back(point * Vec3f(1000.0f));

        Path path(points, { .IsCurved = true }), large(enlarged, { .IsCurved = true });
        CHECK(large.GetLength() == doctest::Approx(path.GetLength() * 1000.0f));
        CheckSame(large.GetPoint(5000.0f) * Vec3f(0.001f), path.GetPoint(5.0f));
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

    TEST_CASE("Of two places that are equally near, the closest one is the first") {
        CHECK(Path({ A, B, C, B, A }).GetClosestDistance({ 5.0f, 1.0f, 0.0f }) == doctest::Approx(5.0f));
        CHECK(Path({ A, B, A, B, A, B, A }).GetClosestDistance({ 1.0f, 2.0f, 0.0f }) == doctest::Approx(1.0f));
    }

    TEST_CASE("On slanted lines the way there comes before the way back, although their gaps are rounded") {
        const Vec3f end = { 3.0f, 1.0f, 0.0f };
        CHECK(Path({ A, end, A }).GetClosestDistance({ 1.0f, 1.0f, 0.0f }) == doctest::Approx(4.0f / std::sqrt(10.0f)));

        for (float size : { 0.01f, 1.0f, 1000.0f }) {
            CAPTURE(size);
            for (const Vec3f& start : { A, Vec3f(size * 20.0f, size * -7.0f, size) }) {
                Path path({ start, start + end * Vec3f(size) }, { .IsClosed = true });
                for (int i = 0; i < 100; i++) {
                    CAPTURE(i);
                    Vec3f place = start + Vec3f(3.0f * std::sin((float)i), 3.0f * std::cos((float)(i * 3)), 0.0f) * Vec3f(size);
                    CHECK(path.GetClosestDistance(place) <= path.GetLength() * 0.5001f);
                }
            }
        }
    }

    TEST_CASE("On thousands of short pieces the way there comes before the way back too") {
        constexpr int Pieces = 3000;
        for (const Vec3f& start : { A, Vec3f(200.0f, -70.0f, 1.0f) }) {
            std::vector<Vec3f> points;
            for (int i = 0; i <= Pieces * 2; i++) {
                float part = (float)(i <= Pieces ? i : Pieces * 2 - i) / (float)Pieces;
                points.push_back(start + Vec3f(30.0f, 11.0f, 7.0f) * Vec3f(part));
            }

            Path path(points);
            for (int i = 0; i < 2000; i++) {
                CAPTURE(i);
                float part = std::fmod((float)i * 0.618f, 1.0f);
                Vec3f beside = Vec3f(-11.0f, 30.0f, 0.0f) * Vec3f(0.02f * (float)(i % 13));
                float found = path.GetClosestDistance(start + Vec3f(30.0f, 11.0f, 7.0f) * Vec3f(part) + beside);
                CHECK(found <= path.GetLength() * 0.5001f);
                CHECK(std::abs(found - path.GetLength() * 0.5f * part) < 0.1f);
            }
        }
    }

    TEST_CASE("A path that is long in a small room is searched to its end") {
        std::vector<Vec3f> points;
        for (int i = 0; i < 20000; i++)
            points.push_back({ i % 2 == 0 ? 0.0f : 10.0f, 0.0001f * (float)i, 0.0f });

        Path path(points);
        for (int i = 0; i < 200; i++) {
            CAPTURE(i);
            Vec3f place = { 5.0f, 0.01f * (float)i, 0.2f };
            CHECK(Vec3f::Magnitude(path.GetPoint(path.GetClosestDistance(place)) - place) < 0.2001f);
        }
    }

    TEST_CASE("The closest place is exact, also where many short pieces are almost equally near") {
        std::vector<Vec3f> points;
        for (int i = 0; i <= 10000; i++)
            points.push_back({ (float)i * 0.001f, 0.0f, 0.0f });

        Path path(points);
        for (float place : { 0.5f, 5.0f, 9.5f }) {
            CAPTURE(place);
            CHECK(std::abs(path.GetClosestDistance({ place, 3.0f, 0.0f }) - place) < 0.002f);
        }
    }

    TEST_CASE("No place on a long path is nearer than the closest one") {
        std::vector<Vec3f> points;
        for (int i = 0; i < 40; i++)
            points.push_back({ 10.0f * std::sin((float)(i * 7)), 10.0f * std::cos((float)(i * i)), (float)(i % 3) });

        for (bool isCurved : { false, true }) {
            CAPTURE(isCurved);
            Path path(points, { .IsCurved = isCurved, .IsClosed = true });
            float step = path.GetLength() / 3000.0f;

            for (int i = 0; i < 60; i++) {
                CAPTURE(i);
                Vec3f place = { 14.0f * std::cos((float)i), 14.0f * std::sin((float)(i * 3)), 0.0f };
                float nearest = Vec3f::Magnitude(place - path.GetPoint(0.0f));
                for (int k = 1; k < 3000; k++)
                    nearest = std::min(nearest, Vec3f::Magnitude(place - path.GetPoint(step * (float)k)));

                float found = Vec3f::Magnitude(place - path.GetPoint(path.GetClosestDistance(place)));
                CHECK(found <= nearest + 0.001f);
            }
        }
    }

    TEST_CASE("Where two lines cross, the distance says which one it is") {
        Path path({ { -1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } });
        CheckSame(path.GetPoint(1.0f), A);
        CheckSame(path.GetPoint(5.0f), A);
        CheckSame(path.GetDirection(1.0f), { 1.0f, 0.0f, 0.0f });
        CheckSame(path.GetDirection(5.0f), { 0.0f, -1.0f, 0.0f });
    }

    TEST_CASE("Two equal points in a row are one") {
        for (const PathOptions& options : { PathOptions { false, false }, PathOptions { false, true }, PathOptions { true, false }, PathOptions { true, true } }) {
            CAPTURE(options.IsCurved);
            CAPTURE(options.IsClosed);
            Path once({ A, B, C }, options);
            Path twice({ A, A, B, B, B, C, C }, options);
            CHECK(twice.GetLength() == once.GetLength());
            CHECK(twice.GetDirection(4.0f) == once.GetDirection(4.0f));

            if (options.IsClosed)
                CHECK(Path({ A, B, C, A }, options).GetLength() == once.GetLength());
        }

        CheckSame(Path({ A, B, C, C }).GetDirection(7.0f), { 0.0f, 1.0f, 0.0f });
        CHECK(Path({ A, A, B }).GetDirection(0.0f) == Path({ A, B }).GetDirection(0.0f));
    }

    TEST_CASE("A circle that ends a tiny bit beside its start is closed there") {
        std::vector<Vec3f> points;
        for (int i = 0; i <= 8; i++)
            points.push_back({ std::cos((float)i * MATH_PI / 4.0f), std::sin((float)i * MATH_PI / 4.0f), 0.0f });
        REQUIRE(points.front() != points.back());

        std::vector<Vec3f> withoutLast(points.begin(), points.end() - 1);
        for (bool isCurved : { false, true }) {
            CAPTURE(isCurved);
            Path path(points, { .IsCurved = isCurved, .IsClosed = true }), expected(withoutLast, { .IsCurved = isCurved, .IsClosed = true });
            CHECK(path.GetLength() == expected.GetLength());
            CHECK(path.GetDirection(-0.0000001f) == expected.GetDirection(-0.0000001f));
        }
    }

    TEST_CASE("A circle whose angle is added up is closed at its start too") {
        for (int count : { 97, 389, 947 }) {
            CAPTURE(count);
            std::vector<Vec3f> points;
            float angle = 0.0f;
            for (int i = 0; i <= count; i++) {
                points.push_back({ std::cos(angle), std::sin(angle), 0.0f });
                angle += 2.0f * MATH_PI / (float)count;
            }

            std::vector<Vec3f> withoutLast(points.begin(), points.end() - 1);
            CHECK(Path(points, { .IsClosed = true }).GetLength() == Path(withoutLast, { .IsClosed = true }).GetLength());
        }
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
