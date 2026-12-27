#pragma once

#include <functional>
#include <optional>

#include <Scene/OwnedFunction.h>

#include "Ease.h"

namespace Thane {
    struct MoveBasics {
        bool TurnsAlong = false;
        float TurnOffset = 0.0f;
        std::function<void()> OnDone;
        std::function<void()> OnBlocked;
        float BlockedAfter = 1.0f;

        template<typename Options>
        static MoveBasics From(const Options& options) {
            MoveBasics basics { options.TurnsAlong, options.TurnOffset, nullptr, options.OnBlocked, options.BlockedAfter };
            if constexpr (requires { options.OnDone; })
                basics.OnDone = options.OnDone;

            return basics;
        }
    };

    bool ReportGoneFunction(const char* name, const char* option);

    template<typename Signature>
    bool CheckFunction(const char* name, const char* option, const std::function<Signature>& function) {
        return !function || OwnedFunction<Signature>(function) || ReportGoneFunction(name, option);
    }

    bool CheckMoveTime(const char* name, const std::optional<float>& speed, const std::optional<float>& seconds, const Ease& ease, int times);
    bool CheckFunctions(const char* name, const MoveBasics& basics);
    bool CheckStopsAt(const char* name, float stopsAt);
}
