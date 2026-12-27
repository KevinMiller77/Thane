#pragma once

#include <functional>

#include <Thane.h>
#include <Core/AppFrame.h>
#include <Core/AppSteps.h>

inline void RunAppFrame(float ts, float step, uint32 maxSteps, const std::function<void(float dt)>& runLayers) {
    const Thane::AppFrame frame;
    Thane::Actions::Update(ts);
    Thane::AppSteps::Run(ts, step, maxSteps, runLayers);

    Thane::Scenes::OnUpdate(ts);
    Thane::AppStates::OnUpdate(ts);

    const Thane::Vec2f windowInPoints = { 960.0f, 540.0f };
    const float realPixelsPerPoint = 2.0f;
    Thane::Application::UpdateScreens(ts, windowInPoints, realPixelsPerPoint);

    frame.StartNext();
    Thane::Scenes::ApplySwitch();
    Thane::AppStates::ApplyChanges();
}
