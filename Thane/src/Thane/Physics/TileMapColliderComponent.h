#pragma once

#include <string>

#include <Math/Math.h>

namespace Thane {
    struct TileMapColliderComponent {
        bool Enabled = true;

        std::string EdgeTag;
        Vec2f EdgeInsetLeftBottom;
        Vec2f EdgeInsetRightTop;

        bool operator==(const TileMapColliderComponent& other) const = default;
    };
}
