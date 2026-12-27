#pragma once

#include <Thane.h>

struct ClickedPage {
    void RunFrame() {
        if (!Window.IsOpen())
            return;

        Window.Update(0.0f);
        Window.LayOut({ 1000.0f, 500.0f });
    }

    void PointAt(const Thane::Vec2f& place) { Window.GetMouse().MoveTo(place, false); }
    void PointAt(const Thane::Widget& widget) { PointAt((widget.GetBox().Min + widget.GetBox().Max) * 0.5f); }

    template<typename Place>
    void MoveMouse(const Place& place) {
        Thane::ScreenMouse::SetHasMoved(true);
        PointAt(place);
        Thane::ScreenMouse::SetHasMoved(false);
    }

    void Press() { Window.GetMouse().Press(Thane::MouseCode::ButtonLeft); }
    void Release() { Window.GetMouse().Release(Thane::MouseCode::ButtonLeft); }

    template<typename Place>
    void Click(const Place& place) {
        PointAt(place);
        Press();
        Release();
        RunFrame();
    }

    Thane::Screen Window;
};
