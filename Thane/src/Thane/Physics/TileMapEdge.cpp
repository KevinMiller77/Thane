#include "TileMapEdge.h"

#include <Asset/TileMap.h>

namespace Thane {
    // Each wall reaches from its inset to one tile outside the map, so there is no free strip behind it
    std::vector<CollisionShape2D> GetEdgeWalls(const TileMap& map, const TileMapColliderComponent& settings) {
        AABB2D inside = { map.GetBounds().Min + settings.EdgeInsetLeftBottom, map.GetBounds().Max - settings.EdgeInsetRightTop };
        if (settings.EdgeTag.empty() || inside.Min.X >= inside.Max.X || inside.Min.Y >= inside.Max.Y)
            return {};

        AABB2D outside = map.GetBounds().GetUnion(inside).GetGrown(map.GetTileSize());
        Vec2f size = outside.Max - outside.Min;
        Vec2f leftBottom = inside.Min - outside.Min;
        Vec2f rightTop = outside.Max - inside.Max;

        return {
            CollisionShape2D::Box(outside.Min, { leftBottom.X, size.Y }),
            CollisionShape2D::Box({ inside.Max.X, outside.Min.Y }, { rightTop.X, size.Y }),
            CollisionShape2D::Box(outside.Min, { size.X, leftBottom.Y }),
            CollisionShape2D::Box({ outside.Min.X, inside.Max.Y }, { size.X, rightTop.Y })
        };
    }
}
