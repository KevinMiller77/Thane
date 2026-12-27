#include <algorithm>

#include <doctest/doctest.h>

#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    constexpr size_t LinesOfCross = 3;
}

TEST_SUITE("Path outlines") {
    TEST_CASE("The line goes from start to end without a gap and changes its color on the way") {
        for (bool isCurved : { false, true }) {
            CAPTURE(isCurved);
            Path path({ { 0.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f }, { 4.0f, 3.0f, 0.0f } }, { .IsCurved = isCurved });
            std::vector<PathOutlines::Line> lines = PathOutlines::GetLines(path);
            REQUIRE(lines.size() > 3 * LinesOfCross);
            lines.resize(lines.size() - 3 * LinesOfCross);

            CHECK(lines.front().From == path.GetPoints().front());
            CHECK(Vec3f::Magnitude(lines.back().To - path.GetPoints().back()) == doctest::Approx(0.0f));
            for (size_t i = 1; i < lines.size(); i++) {
                CHECK(Vec3f::Magnitude(lines[i].From - lines[i - 1].To) == doctest::Approx(0.0f));
                CHECK(lines[i].Color.X < lines[i - 1].Color.X);
            }
        }
    }

    TEST_CASE("A long curve needs far fewer lines than it has pieces, and still looks round") {
        std::vector<Vec3f> points;
        for (int i = 0; i < 300; i++)
            points.push_back({ (float)i, i % 2 == 0 ? 1.0f : -1.0f, 0.0f });
        Path path(points, { .IsCurved = true });

        std::vector<PathOutlines::Line> lines = PathOutlines::GetLines(path);
        lines.resize(lines.size() - points.size() * LinesOfCross);
        CHECK(lines.size() * 2 < path.GetLine().size());

        float largestMiss = 0.0f;
        for (const PathOutlines::Line& line : lines) {
            Vec3f middle = (line.From + line.To) * Vec3f(0.5f);
            largestMiss = std::max(largestMiss, Vec3f::Magnitude(path.GetPoint(path.GetClosestDistance(middle)) - middle));
        }
        CHECK(largestMiss < 0.03f);
    }

    TEST_CASE("The paths of a scene are drawn where their entities stand") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity track = scene->CreateEntity("Track");
        track.GetComponent<TransformComponent>().Translation = { 5.0f, 0.0f, 0.0f };
        track.GetComponent<TransformComponent>().Scale = { 2.0f, 2.0f, 1.0f };
        track.AddComponent<PathComponent>(Path({ { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } }));
        scene->CreateEntity("Rock");

        std::vector<Path> paths = PathOutlines::GetPaths(*scene);
        REQUIRE(paths.size() == 1);
        CHECK(paths[0].GetPoints() == std::vector<Vec3f> { { 5.0f, 0.0f, 0.0f }, { 7.0f, 2.0f, 0.0f } });
    }

    TEST_CASE("Every point has a cross, also one alone") {
        std::vector<PathOutlines::Line> lines = PathOutlines::GetLines(Path({ { 2.0f, 1.0f, 0.0f } }));
        REQUIRE(lines.size() == LinesOfCross);
        for (const PathOutlines::Line& line : lines) {
            CHECK((line.From + line.To) * Vec3f(0.5f) == Vec3f(2.0f, 1.0f, 0.0f));
            CHECK(line.From != line.To);
        }
    }

    TEST_CASE("A path without points draws nothing") {
        ErrorLog errors;
        CHECK(PathOutlines::GetLines(Path()).empty());
        CHECK(errors.Errors.empty());
    }
}
