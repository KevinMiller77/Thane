#pragma once

#include <Math/Math.h>

#include <cstdint>
#include <vector>

namespace Thane {
    namespace DistanceField {
        struct Line {
            Vec2f Start;
            Vec2f End;
        };

        std::vector<uint8_t> Draw(const std::vector<Line>& outline, int width, int height, float padding);
    }
}
