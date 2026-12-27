#include <try_it/recording.h>

#include <cstdio>
#include <ctime>

using namespace Thane;

namespace Demo {
    static constexpr std::chrono::seconds KeptFor(20);
    static constexpr char TimeOfDay[] = "%H:%M:%S";

    std::string DescribeTime(std::chrono::system_clock::time_point when, const char* format) {
        const std::time_t time = std::chrono::system_clock::to_time_t(when);
        char text[32] = {};
        std::strftime(text, sizeof(text), format, std::localtime(&time));

        return text;
    }

    void RecentLines::Add(const std::string& text) {
        const std::lock_guard<std::mutex> lock(m_Mutex);
        const auto now = std::chrono::system_clock::now();
        m_Lines.push_back({ now, text });
        while (m_Lines.front().When < now - KeptFor)
            m_Lines.pop_front();
    }

    std::string RecentLines::Write() const {
        const std::lock_guard<std::mutex> lock(m_Mutex);
        const auto now = std::chrono::system_clock::now();
        std::string written;
        for (const Line& line : m_Lines) {
            if (line.When < now - KeptFor)
                continue;

            const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(line.When.time_since_epoch()).count() % 1000;
            char fraction[8] = {};
            std::snprintf(fraction, sizeof(fraction), ".%03d", (int)milliseconds);
            written += DescribeTime(line.When, TimeOfDay) + fraction + "  " + line.Text + "\n";
        }

        return written;
    }

    std::string RecentLines::GetLast() const {
        const std::lock_guard<std::mutex> lock(m_Mutex);
        return m_Lines.empty() ? "" : m_Lines.back().Text;
    }

    static std::string DescribePlace(const Vec2f& place) {
        char text[48] = {};
        std::snprintf(text, sizeof(text), " %.2f, %.2f", place.X, place.Y);

        return text;
    }

    static std::string DescribeKey(KeyEvent& event) {
        const std::string name = InputCode((KeyCode)event.GetKeyCode()).GetName();
        if (event.GetEventType() == EventType::KeyReleased)
            return name + " up";

        const int repeats = static_cast<KeyPressedEvent&>(event).GetRepeatCount();
        return name + (repeats > 0 ? " again " + std::to_string(repeats) : " down");
    }

    // Empty for what isn't input and says nothing about the window
    std::string DescribeInput(Event& event) {
        switch (event.GetEventType()) {
            case EventType::KeyPressed:
            case EventType::KeyReleased:
                return DescribeKey(static_cast<KeyEvent&>(event));
            case EventType::MouseButtonPressed:
                return InputCode(static_cast<MouseButtonEvent&>(event).GetButton()).GetName() + " down";
            case EventType::MouseButtonReleased:
                return InputCode(static_cast<MouseButtonEvent&>(event).GetButton()).GetName() + " up";
            case EventType::MouseMoved:
                return "Mouse at" + DescribePlace(static_cast<MouseMovedEvent&>(event).getPos());
            case EventType::MouseScrolled: {
                const auto& scroll = static_cast<const MouseScrolledEvent&>(event);
                return "Wheel" + DescribePlace({ scroll.GetXOffset(), scroll.GetYOffset() });
            }
            case EventType::GamepadInput: {
                const auto& input = static_cast<const GamepadInputEvent&>(event);
                return "Gamepad " + std::to_string(input.GetGamepad()) + " " + InputCode(input.GetInput()).GetName() + DescribePlace(input.GetValue());
            }
            case EventType::GamepadFound: {
                const auto& found = static_cast<const GamepadFoundEvent&>(event);
                return "Gamepad " + std::to_string(found.GetGamepad()) + " plugged in, " + GamepadKindNames.at(found.GetKind());
            }
            case EventType::GamepadLost:
                return "Gamepad " + std::to_string(static_cast<const GamepadLostEvent&>(event).GetGamepad()) + " unplugged";
            case EventType::WindowResize: {
                const Vec2u size = static_cast<const WindowResizeEvent&>(event).GetScreenSize();
                return "Window is " + std::to_string(size.X) + " x " + std::to_string(size.Y);
            }
            case EventType::MouseGone:
                return "Mouse left the window";
            case EventType::WindowFocus:
                return "Window has the keys";
            case EventType::WindowLostFocus:
                return "Window lost the keys";
            default:
                return "";
        }
    }
}
