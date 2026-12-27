#pragma once

#include <vector>

#include <Math/AABB2D.h>

namespace Thane {
    class Screen;
    class Widget;

    class ScreenFocus {
    public:
        explicit ScreenFocus(Screen& screen) : m_Screen(screen) {}

        static void UseKeys() { s_IsByKeys = true; }
        static void UseMouse() { s_IsByKeys = false; }
        static bool IsByKeys() { return s_IsByKeys; }

        static bool CanHave(const Widget& widget);

        void SetActive(bool isActive) { m_IsActive = isActive; }
        void Refresh();
        void Remember(Widget& widget);
        Widget* Get() const { return m_Focused; }

        bool IsHighlighted(const Widget& widget) const;

        void Forget(const Widget& widget);

    private:
        static void ListIn(Widget& widget, bool isOn, std::vector<Widget*>& found);
        static bool IsListed(const Widget& widget);

        std::vector<Widget*> ListAll() const;
        Widget* FindFirst(const std::vector<Widget*>& all) const;
        Widget* FindNearest(const std::vector<Widget*>& all) const;

        inline static bool s_IsByKeys = false;

        Screen& m_Screen;
        bool m_IsActive = false;

        Widget* m_Focused = nullptr;

        bool m_HadOne = false;
        AABB2D m_LastBox;
    };
}
