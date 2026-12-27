#pragma once

#include <functional>
#include <optional>

namespace Thane {
    struct MoveToOptions {
        std::optional<float> Speed;
        float StopsAt = 0.0f;
        std::function<void()> OnDone;
    };
}
