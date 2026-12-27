#pragma once

#include <functional>

#include <Core/ThaneCommon.h>

namespace Thane {
    class AppSteps {
    public:
        static void Run(float ts, float step, uint32 maxSteps, const std::function<void(float dt)>& runLayers);
        static float GetAlpha();

        static void Reset();
    };
}
