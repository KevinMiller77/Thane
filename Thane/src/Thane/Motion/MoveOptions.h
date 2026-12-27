#pragma once

#include <functional>
#include <optional>

#include "Ease.h"
#include "MotionCalls.h"

namespace Thane {
    struct MoveAlongOptions {
        std::optional<float> Speed;
        std::optional<float> Seconds;
        Thane::Ease Ease;
        int Times = 1;
        bool GoesBack = false;
        float StartsAt = 0.0f;
        bool TurnsAlong = false;
        float TurnOffset = 0.0f;
        std::function<void(int point)> OnPoint;
        std::function<void()> OnDone;
        std::function<void()> OnBlocked;
        float BlockedAfter = 1.0f;
    };

    struct MoveToOptions {
        std::optional<float> Speed;
        std::optional<float> Seconds;
        Thane::Ease Ease;
        bool TurnsAlong = false;
        float TurnOffset = 0.0f;
        float StopsAt = 0.0f;
        std::function<void()> OnDone;
        std::function<void()> OnBlocked;
        float BlockedAfter = 1.0f;
    };

    struct FollowOptions {
        std::optional<float> Speed;
        bool TurnsAlong = false;
        float TurnOffset = 0.0f;
        float StopsAt = 0.0f;
        std::function<void()> OnBlocked;
        float BlockedAfter = 1.0f;
    };
}
