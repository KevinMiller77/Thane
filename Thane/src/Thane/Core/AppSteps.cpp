#include "AppSteps.h"

#include <Core/AppStates.h>
#include <Core/FixedSteps.h>
#include <Scene/Scenes.h>

namespace Thane {
    static FixedSteps s_AppSteps;

    // The scene counts its own steps, so it can have more or fewer than the layers and states
    void AppSteps::Run(float ts, float step, uint32 maxSteps, const std::function<void(float dt)>& runLayers) {
        AppStates::StartFrame();
        s_AppSteps.AddFrame(ts, step, maxSteps);
        Scenes::AddFrame(ts, step, maxSteps);

        auto runStep = [&](float dt) {
            runLayers(dt);
            Scenes::RunNextStep();
            AppStates::OnFixedUpdate(dt);
        };

        while (s_AppSteps.RunNext(runStep)) {}
        while (Scenes::RunNextStep()) {}
    }

    float AppSteps::GetAlpha() {
        return s_AppSteps.GetAlpha();
    }

    void AppSteps::Reset() {
        s_AppSteps = {};
    }
}
