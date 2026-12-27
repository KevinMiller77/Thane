#pragma once

#include <Asset/Sprite.h>
#include <Asset/TileMap.h>
#include <Core/ThaneInternal.h>
#include <Scene/Components.h>
#include <Scene/Entity.h>

namespace Thane {
    class ShapeOutlines {
    public:
        static void SetEnabled(bool enabled);
        static bool IsEnabled();

        static void DrawSprite(Entity entity, const Sprite& sprite, const TransformComponent& world, bool flipX, bool flipY);
        static void DrawCollider(const ColliderComponent2D& component, const TransformComponent& world);
        static void DrawTiles(const TileMap& map, const TileMapLayer& layer, const TransformComponent& world);
        static void DrawMapEdge(const TileMap& map, const TileMapColliderComponent& component, const TransformComponent& world);

    THANE_INTERNAL:
        static Vec4f GetSpriteShapeColor(Entity entity, const Collider2D& shape);
    };
}
