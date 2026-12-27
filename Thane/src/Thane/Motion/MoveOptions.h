#pragma once

#include <functional>
#include <optional>

namespace Thane {
    struct MoveToOptions {
        std::optional<float> Speed;
        std::function<void()> OnDone;
    };
}
