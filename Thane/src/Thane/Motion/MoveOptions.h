#pragma once

#include <functional>
#include <optional>

namespace Thane {
    struct MoveToOptions {
        std::optional<float> Speed;
        bool TurnsAlong = false;
        float TurnOffset = 0.0f;
        float StopsAt = 0.0f;
        std::function<void()> OnDone;
        std::function<void()> OnBlocked;
        float BlockedAfter = 1.0f;
    };
}
