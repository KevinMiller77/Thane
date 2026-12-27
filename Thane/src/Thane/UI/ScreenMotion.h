#pragma once

#include <Math/Math.h>
#include <Motion/Ease.h>

namespace Thane {
    struct ScreenMotion {
        float Seconds = 0.0f;
        Thane::Ease Ease;
        Vec2f Offset;
        float Opacity = 1.0f;
    };
}
