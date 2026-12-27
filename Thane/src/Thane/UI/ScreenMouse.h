#pragma once

#include <map>
#include <optional>
#include <vector>

#include <Events/InputCodes.h>
#include <Math/Math.h>

namespace Thane {
    class Screen;
    class Widget;

    enum class MouseHeldBy { Nobody, Screens, Others };

    class ScreenMouse {
    public:
        explicit ScreenMouse(Screen& screen) : m_Screen(screen) {}

        static void SetHasMoved(bool hasMoved) { s_HasMoved = hasMoved; }

        bool MoveTo(const std::optional<Vec2f>& place, bool isCovered, MouseHeldBy heldBy = MouseHeldBy::Nobody);

        bool Press(MouseCode button);
        void Release(MouseCode button);
        void CancelPresses();
        bool TurnWheel(const Vec2f& wheel);
        bool HoldsMouse() const { return !m_Pressed.empty(); }

        Widget* GetPointed() const { return m_Pointed; }
        bool IsPressed(const Widget& widget) const;

        void HandOver(Widget& from, Widget& to);
        void Forget(const Widget& widget);

    private:
        struct PressedWidget {
            Widget* Pressed = nullptr;
            bool IsDragged = false;
            Vec2f OpeningOffset;
        };

        static bool AddUnder(Widget& widget, const Vec2f& place, std::vector<Widget*>& under);
        static bool IsInOrSame(const Widget& widget, const Widget& around);
        static void EndDrag(const PressedWidget& press);

        bool IsUnderMouse(const Widget& widget) const;
        Vec2f FindMovedOn(const PressedWidget& press, const Vec2f& place) const;
        void AddMovedOn(const Vec2f& place);
        void LeaveOutOthers(std::vector<Widget*>& under) const;
        void LeaveOutNew(const std::vector<Widget*>& before);
        void TellHovered(const std::vector<Widget*>& before);
        void MoveDragged(const std::optional<Vec2f>& place);
        void UpdatePointed();

        inline static bool s_HasMoved = false;

        Screen& m_Screen;

        std::optional<Vec2f> m_Place;
        std::vector<Widget*> m_Under;
        bool m_IsTaken = false;

        std::map<MouseCode, PressedWidget> m_Pressed;
        Widget* m_Pointed = nullptr;
    };
}
