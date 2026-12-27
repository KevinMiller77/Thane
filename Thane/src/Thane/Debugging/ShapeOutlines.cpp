#include "ShapeOutlines.h"

#include <functional>
#include <iterator>

#include <Graphics/Renderer2D.h>
#include <Physics/TileMapEdge.h>

namespace Thane {
    static constexpr float s_SwitchedOffAlpha = 0.25f;

    static bool s_Enabled = false;

    static const Vec4f s_UnusedColor = { 0.5f, 0.5f, 0.5f, 1.0f };
    static const Vec4f s_TagColors[] = {
        { 0.7f, 0.5f, 1.0f, 1.0f },
        { 1.0f, 0.9f, 0.1f, 1.0f },
        { 0.1f, 0.9f, 1.0f, 1.0f },
        { 1.0f, 0.3f, 1.0f, 1.0f },
        { 1.0f, 0.6f, 0.1f, 1.0f },
        { 1.0f, 0.1f, 0.1f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f }
    };

    static const Vec4f& GetTagColor(const std::string& tag) {
        uint32_t sum = 0;
        for (char letter : tag)
            sum = sum * 31 + (uint8_t)letter;

        return s_TagColors[sum % std::size(s_TagColors)];
    }

    // Gray for a shape that nothing uses, because the entity lacks the component for it
    Vec4f ShapeOutlines::GetSpriteShapeColor(Entity entity, const Collider2D& shape) {
        return entity.HasComponent<SpriteColliderComponent>() ? GetTagColor(shape.Tag) : s_UnusedColor;
    }

    static void DrawOutline(const Collider2D& collider, Vec4f color, const TransformComponent& world, const std::function<Vec2f(const Vec2f&)>& placePoint) {
        std::vector<Vec3f> corners;
        for (const Vec2f& point : collider.Shape.GetOutline()) {
            Vec2f local = placePoint(point);
            corners.push_back(world.Translation + Quat(world.Rotation).Rotate({ local.X * world.Scale.X, local.Y * world.Scale.Y, 0.0f }));
        }

        if (!collider.Enabled)
            color.W = s_SwitchedOffAlpha;

        for (size_t i = 0; i < corners.size(); i++)
            Renderer2D::DrawLine(corners[i], corners[(i + 1) % corners.size()], color);
    }

    void ShapeOutlines::SetEnabled(bool enabled) {
        s_Enabled = enabled;
    }

    bool ShapeOutlines::IsEnabled() {
        return s_Enabled;
    }

    void ShapeOutlines::DrawSprite(Entity entity, const Sprite& sprite, const TransformComponent& world, bool flipX, bool flipY) {
        for (const Collider2D& collider : sprite.GetColliders())
            DrawOutline(collider, GetSpriteShapeColor(entity, collider), world, [&](const Vec2f& pixel) { return sprite.GetPixelFromPivot(pixel, flipX, flipY); });
    }

    void ShapeOutlines::DrawCollider(const ColliderComponent2D& component, const TransformComponent& world) {
        for (const Collider2D& collider : component.GetColliders())
            DrawOutline(collider, GetTagColor(collider.Tag), world, [](const Vec2f& point) { return point; });
    }

    void ShapeOutlines::DrawTiles(const TileMap& map, const TileMapLayer& layer, const TransformComponent& world) {
        for (uint32_t y = 0; y < map.GetHeight(); y++) {
            for (uint32_t x = 0; x < map.GetWidth(); x++) {
                int32_t tile = layer.Tiles[(size_t)y * map.GetWidth() + x];
                if (tile < 0)
                    continue;

                for (const Collider2D& collider : map.GetTileSet()->GetColliders((uint32_t)tile))
                    DrawOutline(collider, GetTagColor(collider.Tag), world, [&](const Vec2f& pixel) { return map.GetPixelFromCorner(x, y, pixel); });
            }
        }
    }

    void ShapeOutlines::DrawMapEdge(const TileMap& map, const TileMapColliderComponent& component, const TransformComponent& world) {
        for (const CollisionShape2D& wall : GetEdgeWalls(map, component)) {
            Collider2D collider = { wall, component.EdgeTag };
            collider.Enabled = component.Enabled;
            DrawOutline(collider, GetTagColor(collider.Tag), world, [](const Vec2f& point) { return point; });
        }
    }
}
