#include <algorithm>
#include <map>

#include <doctest/doctest.h>

#include <Physics/ShapeGrid2D.h>
#include <Utils/Random.h>

#include "error_log.h"

using namespace Thane;

namespace {
    AABB2D RandomBounds(float world, float largest) {
        Vec2f corner(Random::Float(-world, world), Random::Float(-world, world));
        return { corner, corner + Vec2f(Random::Float(0.0f, largest), Random::Float(0.0f, largest)) };
    }

    void CheckFindsAll(const ShapeGrid2D& grid, const std::map<uint32_t, AABB2D>& shapes, const AABB2D& area) {
        std::vector<uint32_t> found = grid.FindNear(area);
        CHECK(std::is_sorted(found.begin(), found.end()));

        for (const auto& [id, bounds] : shapes) {
            if (bounds.Overlaps(area))
                REQUIRE(std::binary_search(found.begin(), found.end(), id));
        }
    }
}

TEST_SUITE("ShapeGrid2D") {
    TEST_CASE("It finds everything that looking at each shape finds") {
        for (float cellSize : { ShapeGrid2D::UsualCellSize, 0.3f, 50.0f }) {
            CAPTURE(cellSize);
            Random::Seed(4);
            REQUIRE(ShapeGrid2D::UseCellSize(cellSize));

            ShapeGrid2D grid;
            std::map<uint32_t, AABB2D> shapes;
            for (uint32_t id = 0; id < 1000; id++) {
                shapes[id] = RandomBounds(100.0f, id % 100 == 0 ? 80.0f : 3.0f);
                grid.Insert(id, shapes[id]);
            }

            for (int i = 0; i < 200; i++)
                CheckFindsAll(grid, shapes, RandomBounds(110.0f, i % 10 == 0 ? 300.0f : 5.0f));

            for (uint32_t id = 0; id < 1000; id += 2) {
                grid.Remove(id, shapes[id]);
                shapes.erase(id);
            }

            for (int i = 0; i < 200; i++)
                CheckFindsAll(grid, shapes, RandomBounds(110.0f, 5.0f));

            CHECK(grid.FindNear({ { -1000.0f, -1000.0f }, { 1000.0f, 1000.0f } }).size() == shapes.size());
        }

        ShapeGrid2D::UseCellSize(ShapeGrid2D::UsualCellSize);
    }

    TEST_CASE("With larger cells, large shapes that are far apart are told apart, and a grid keeps the size it began with") {
        const AABB2D left = { { 0.0f, 0.0f }, { 40.0f, 40.0f } }, right = { { 1000.0f, 0.0f }, { 1040.0f, 40.0f } };
        ShapeGrid2D small;
        REQUIRE(ShapeGrid2D::UseCellSize(64.0f));
        ShapeGrid2D large;
        for (ShapeGrid2D* grid : { &small, &large }) {
            grid->Insert(1, left);
            grid->Insert(2, right);
        }
        CHECK(small.FindNear(left).size() == 2);
        CHECK(large.FindNear(left) == std::vector<uint32_t> { 1 });

        ErrorLog log;
        CHECK_FALSE(ShapeGrid2D::UseCellSize(-1.0f));
        CHECK(log.Errors.size() == 1);
        ShapeGrid2D::UseCellSize(ShapeGrid2D::UsualCellSize);
    }

    TEST_CASE("It leaves out what is far away") {
        ShapeGrid2D grid;
        grid.Insert(1, { { 0.0f, 0.0f }, { 1.0f, 1.0f } });
        grid.Insert(2, { { 50.0f, 0.0f }, { 51.0f, 1.0f } });
        grid.Insert(3, { { -1.0f, -1.0f }, { -0.5f, -0.5f } });

        CHECK(grid.FindNear({ { 0.0f, 0.0f }, { 1.0f, 1.0f } }) == std::vector<uint32_t> { 1 });
        CHECK(grid.FindNear({ { -0.1f, -0.1f }, { 0.1f, 0.1f } }) == std::vector<uint32_t> { 1, 3 });
    }

    TEST_CASE("Places too far away to count still work") {
        ShapeGrid2D grid;
        AABB2D farAway = { { 1e20f, -1e20f }, { 1e20f, -1e20f } };
        grid.Insert(1, farAway);
        CHECK(grid.FindNear(farAway).size() == 1);

        grid.Remove(1, farAway);
        CHECK(grid.FindNear(farAway).empty());
    }
}
