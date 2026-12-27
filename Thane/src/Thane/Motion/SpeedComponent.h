#pragma once

#include <Utils/Fields.h>

namespace Thane {
    struct SpeedComponent {
        float Speed = 1.0f;
        bool IgnoresSceneSpeed = false;

        SpeedComponent() = default;
        SpeedComponent(const SpeedComponent&) = default;
        SpeedComponent(float speed) : Speed(speed) {}

        Fields( Speed, IgnoresSceneSpeed );
    };
}
