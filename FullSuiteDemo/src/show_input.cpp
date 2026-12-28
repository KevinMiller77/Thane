#include <show_input.h>

using namespace Thane;

namespace Demo {
    void SendKey(KeyCode key, bool isDown) {
        if (isDown) {
            KeyPressedEvent event(static_cast<int>(key), 0);
            Application::Get()->InjectEvent(event);
        } else {
            KeyReleasedEvent event(static_cast<int>(key));
            Application::Get()->InjectEvent(event);
        }
    }

    void SendPad(GamepadCode input, const Vec2f& value) {
        GamepadInputEvent event(0, input, value);
        Application::Get()->InjectEvent(event);
    }

    void SendMouse(const Vec2f& placeInWindow) {
        MouseMovedEvent event(placeInWindow);
        Application::Get()->InjectEvent(event);
    }

    void SendMouseButton(bool isDown) {
        if (isDown) {
            MouseButtonPressedEvent event(MouseCode::ButtonLeft);
            Application::Get()->InjectEvent(event);
        } else {
            MouseButtonReleasedEvent event(MouseCode::ButtonLeft);
            Application::Get()->InjectEvent(event);
        }
    }

    // The engine looks for changed files when the window is chosen again
    void ComeBackToWindow() {
        WindowFocusEvent event;
        Application::Get()->OnEvent(event);
    }

    // A box counts in the pixels of the design and upwards, the mouse in those of the window and down from its top
    Vec2f FindInWindow(const Widget& widget) {
        const Ref<Window> window = Application::Get()->GetWindow();
        const Vec2f sizeInPoints = { static_cast<float>(window->GetWidth()), static_cast<float>(window->GetHeight()) };
        const float scale = UISettings::GetCurrent().GetRealPixelsPerUIPixel(sizeInPoints);
        const AABB2D& box = widget.GetBox();

        const Vec2f middle = (box.Min + box.Max) * 0.5f * scale;

        return { middle.X, sizeInPoints.Y - middle.Y };
    }

    void ShownMenu::OnAttach() {
        m_Build(AddScreen("Shown"));
    }

    void CloseShownMenus() {
        const std::vector<Ref<AppState>> states = AppStates::GetFromBottom();
        for (const Ref<AppState>& state : states) {
            if (std::dynamic_pointer_cast<ShownMenu>(state))
                AppStates::Pop(state);
        }
    }
}
