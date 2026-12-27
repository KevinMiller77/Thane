#pragma once

#include <optional>
#include <vector>

#include <Events/InputCodes.h>
#include <Math/Math.h>

namespace Thane {
    class Screen;
    class Widget;

    class ScreenMouse {
    public:
        explicit ScreenMouse(Screen& screen) : m_Screen(screen) {}

        bool MoveTo(const std::optional<Vec2f>& place, bool isCovered);

        bool Press(MouseCode button);
        void Release(MouseCode button);
        bool HoldsMouse() const { return m_Pressed != nullptr; }

        bool HasFocus(const Widget& widget) const { return m_Focused == &widget; }
        bool IsPressed(const Widget& widget) const { return m_Pressed == &widget && IsUnderMouse(widget); }

        void Forget(const Widget& widget);

    private:
        static bool AddUnder(Widget& widget, const Vec2f& place, std::vector<Widget*>& under);
        static bool IsUsable(const Widget& widget);

        bool IsUnderMouse(const Widget& widget) const;
        void UpdateFocus();

        Screen& m_Screen;

        std::vector<Widget*> m_Under;
        bool m_IsTaken = false;

        Widget* m_Pressed = nullptr;
        Widget* m_Focused = nullptr;
    };
}
