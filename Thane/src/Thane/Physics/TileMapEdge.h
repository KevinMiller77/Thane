#pragma once

#include <vector>

#include <Physics/CollisionShape2D.h>
#include <Physics/TileMapColliderComponent.h>

namespace Thane {
    class TileMap;

    std::vector<CollisionShape2D> GetEdgeWalls(const TileMap& map, const TileMapColliderComponent& settings);
}
