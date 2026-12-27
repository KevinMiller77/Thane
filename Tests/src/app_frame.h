#pragma once

#include <functional>

#include <Thane.h>
#include <Core/AppFrame.h>
#include <Core/AppSteps.h>

inline const Thane::Vec2f s_WindowInPoints = { 960.0f, 540.0f };

inline void RunAppFrame(float ts, float step, uint32 maxSteps, const std::function<void(float dt)>& runLayers) {
    const Thane::AppFrame frame;
    Thane::Actions::Update(ts);
    Thane::AppSteps::Run(ts, step, maxSteps, runLayers);

    Thane::Scenes::OnUpdate(ts);
    Thane::AppStates::OnUpdate(ts);
    Thane::Dialogues::Update(ts);

    const float realPixelsPerPoint = 2.0f;
    Thane::Application::UpdateScreens(ts, s_WindowInPoints * realPixelsPerPoint, realPixelsPerPoint);

    frame.StartNext();
    Thane::Scenes::ApplySwitch();
    Thane::AppStates::ApplyChanges();
}
