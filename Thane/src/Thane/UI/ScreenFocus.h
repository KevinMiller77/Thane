#pragma once

#include <optional>
#include <vector>

#include <Math/AABB2D.h>

#include "Side.h"

namespace Thane {
    class Screen;
    class ScrollArea;
    class Widget;

    class ScreenFocus {
    public:
        explicit ScreenFocus(Screen& screen) : m_Screen(screen) {}

        static void UseKeys() {
            s_IsByKeys = true;
            s_WasMouseLast = false;
        }

        static void UseMouse() { s_IsByKeys = false; }
        static bool IsByKeys() { return s_IsByKeys; }

        static void NoteMouse() { s_WasMouseLast = true; }
        static bool WasMouseLast() { return s_WasMouseLast; }

        static bool CanHave(const Widget& widget);
        static bool HasAnyInside(const Widget& widget);
        static Widget& FindOutermost(Widget& widget);

        void SetActive(bool isActive);
        void Refresh();
        void Remember(Widget& widget);
        Widget* Get() const { return m_Focused; }

        bool IsHighlighted(const Widget& widget) const;
        bool IsPressed(const Widget& widget) const { return m_Pressed == &widget; }

        bool HasOldLook() const;
        void NoteShown();
        bool ShowNew();
        void Scroll(const Vec2f& stick, float seconds);
        bool IsScrolledByKeys() const;
        void NoteScrolledByKeys();

        void NoteNewPress() { m_CameBy.reset(); }
        void Move(Side side);
        void EndMove();
        void GoToPage(bool isForward);
        void Press();
        void Release() { m_Pressed = nullptr; }
        void LetGo();

        void HandOver(Widget& from, Widget& to);
        void Forget(const Widget& widget);

    private:
        struct ListAllOff {
            const Widget* List = nullptr;
            size_t Count = 0;

            bool operator==(const ListAllOff& other) const = default;
        };

        static void ListIn(Widget& widget, bool isOn, std::vector<Widget*>& found);
        static bool IsListed(const Widget& widget);
        static bool IsInside(const Widget& widget, const Widget& parent);
        static std::vector<Widget*> FindInside(const Widget& parent, const std::vector<Widget*>& all);

        std::vector<Widget*> ListAll() const;
        Widget* AskForItem(ScrollArea& list, bool isFromStart);
        Widget* FindNew();
        Widget* FindFirst(const std::vector<Widget*>& all) const;
        Widget* FindNearest(const std::vector<Widget*>& all) const;

        static Widget* FindNearestThatWay(const AABB2D& from, Side side, const std::vector<Widget*>& all);
        static Widget* FindStraightAhead(const AABB2D& from, Side side, std::vector<Widget*> all);
        Widget* FindNamed(Side side, const std::vector<Widget*>& all) const;
        Widget* FindAtOtherEnd(Side side, const std::vector<Widget*>& all, const Widget* outermost = nullptr) const;

        static ScrollArea* FindAreaAround(const Widget& widget);
        static bool IsSeen(const Widget& widget, const Widget* from = nullptr);
        static bool ScrollFirstIn(Widget& widget, const Vec2f& stick, float seconds);
        static std::vector<Vec2f> ListScrolled(const Widget& widget);
        bool Show();
        std::vector<Widget*> FindReachable(const std::vector<Widget*>& all) const;
        void GoThatWay(Side side);
        void Enter(Widget* found, const std::vector<Widget*>& all, Side side);

        Widget* FindTabs(const std::vector<Widget*>& all) const;
        static Widget* FindEndIn(ScrollArea& area, bool isFirst, Widget* found);
        Widget* FindInOrder(bool isForward, const std::vector<Widget*>& all);

        const Widget* FindHighlighted() const;
        bool ShowsAlready(bool onlyGoesOn);
        void Give(Widget* widget);

        inline static bool s_IsByKeys = false;
        inline static bool s_WasMouseLast = false;

        Screen& m_Screen;
        bool m_IsActive = false;

        Widget* m_Focused = nullptr;
        Widget* m_Pressed = nullptr;
        Widget* m_Moved = nullptr;
        std::optional<Side> m_CameBy;
        std::vector<Vec2f> m_ScrolledByKeys;
        std::vector<ListAllOff> m_AllOff;

        bool m_HadOne = false;
        bool m_IsUnseen = false;
        bool m_IsNew = false;
        AABB2D m_LastBox;
    };
}
