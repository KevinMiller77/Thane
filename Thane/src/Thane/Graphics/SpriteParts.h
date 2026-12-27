#pragma once

#include <optional>
#include <vector>

#include <Asset/Sprite.h>
#include <Math/AABB2D.h>
#include <Math/Math.h>

namespace Thane {
    struct SpriteParams {
        Vec4f Color = { 1.0f, 1.0f, 1.0f, 1.0f };
        float PixelSize = 1.0f;

        std::optional<AABB2D> Shown;
    };

    struct SpritePart {
        AABB2D Box;
        AABB2D Pixels;
        AABB2D Source;
    };

    struct SpriteCoords {
        Mat42f Corners;
        AABB2D Limits;
    };

    float CountSpriteParts(const Vec2f& pictureSize, const SpriteBorder& border, const AABB2D& box, const SpriteParams& params);
    std::vector<SpritePart> CutSprite(const Vec2f& pictureSize, const SpriteBorder& border, const AABB2D& box, const SpriteParams& params);

    SpriteCoords FindSpriteCoords(const SpritePart& part, const Vec2f& pictureSize, const Mat42f& corners, Enlarged enlarged);
}
