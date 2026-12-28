#pragma once

#include <vector>

#include <Math/AABB2D.h>

#include "Side.h"
#include "WidgetLink.h"

namespace Thane {
    class Screen;
    class ScrollArea;
    class Widget;

    class ScreenFocus {
    public:
        explicit ScreenFocus(Screen& screen) : m_Screen(screen) {}

        static bool CanHave(const Widget& widget);
        static bool HasAnyInside(const Widget& widget);
        static Widget& FindOutermost(Widget& widget);

        void Refresh();
        void Remember(Widget& widget);
        Widget* Get() const { return m_Focused; }

        bool IsHighlighted(const Widget& widget) const;

        void BeginFrame();
        bool NeedsLayout();
        void Scroll(const Vec2f& stick, float seconds);

        void Move(Side side);
        void GoToPage(bool isForward);
        void Press();

    private:
        static void ListIn(Widget& widget, bool isOn, std::vector<Widget*>& found);
        static bool IsListed(const Widget& widget);
        static bool IsInside(const Widget& widget, const Widget& parent);
        static std::vector<Widget*> FindInside(const Widget& parent, const std::vector<Widget*>& all);

        std::vector<Widget*> ListAll() const;
        static void AskAgain(Widget& widget);
        Widget* FindNew();

        static bool IsStillThere(const Widget& widget);
        static std::vector<WidgetLink> ListParents(const Widget& widget);
        Widget* FindGroup() const;
        bool HasKnownInside(const Widget& group) const;
        std::vector<Widget*> FindReplacements(const std::vector<Widget*>& all) const;
        bool IsInGroup(const Widget& widget) const;
        bool IsGroupFilledAgain() const;
        void NoteGroup();

        Widget* FindFirst(const std::vector<Widget*>& all) const;
        Widget* FindNearest(const std::vector<Widget*>& all) const;

        Widget* FindNamed(Side side, const std::vector<Widget*>& all) const;
        Widget* FindAtOtherEnd(Side side, const std::vector<Widget*>& all, const Widget* outermost = nullptr) const;

        static ScrollArea* FindAreaAround(const Widget& widget);
        static bool IsInView(const Widget& widget, const Widget* from = nullptr);
        static bool ScrollFirstIn(Widget& widget, const Vec2f& stick, float seconds);
        static bool IsPassedByKeys(const Widget& widget);
        bool Show();
        std::vector<Widget*> FindReachable(const std::vector<Widget*>& all) const;
        ScrollArea* FindFirstArea(Side side) const;
        bool GoThatWay(Side side);
        bool Enter(Widget* found, const std::vector<Widget*>& all, Side side);

        Widget* FindTabs(const std::vector<Widget*>& all) const;
        static Widget* FindEndIn(ScrollArea& area, bool isFirst, Widget* found);
        Widget* FindInOrder(bool isForward, const std::vector<Widget*>& all);

        bool HasKeys() const;
        bool ShowsAlready(bool onlyGoesOn);
        bool Give(Widget* widget);

        Screen& m_Screen;

        WidgetLink m_Focused;
        AABB2D m_LastBox;
        std::vector<WidgetLink> m_Parents;
        std::vector<WidgetLink> m_Known;
    };
}
