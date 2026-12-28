#pragma once

#include <functional>

#include <Thane.h>

namespace Demo {
    void SendKey(Thane::KeyCode key, bool isDown);
    void SendPad(Thane::GamepadCode input, const Thane::Vec2f& value);
    void SendMouse(const Thane::Vec2f& placeInWindow);
    void SendMouseButton(bool isDown);
    void ComeBackToWindow();

    Thane::Vec2f FindInWindow(const Thane::Widget& widget);

    // A menu over the scene, which goes on below it
    class ShownMenu : public Thane::AppState {
    public:
        ShownMenu(const std::function<void(Thane::Screen&)>& build) : AppState("ShownMenu"), m_Build(build) {}

        void OnAttach() override;

    private:
        std::function<void(Thane::Screen&)> m_Build;
    };

    void CloseShownMenus();
}
