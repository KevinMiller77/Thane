#include <doctest/doctest.h>

#include <Thane.h>

#include "played_menu.h"

using namespace Thane;

namespace {
    struct ScrolledMenu : PlayedMenu {
        ScrolledMenu() {
            Look bar;
            bar.Size = bar.Padding = Vec2f();
            Menu.Style = CreateRef<UIStyle>();
            Menu.Style.Get()->SetLook("ScrollBar", bar);
            Menu.OnBack = [this] { Page->Close(); };
            Area.Place = Place::TopLeft;
            Area.Width = Area.Height = 200.0f;
            Area.WheelStep = 50.0f;
        }

        static float GetScrolled(const Widget& area, const Widget& inside) { return inside.GetBox().Max.Y - area.GetBox().Max.Y; }

        static bool TurnWheel(float x, float y) {
            MouseScrolledEvent event(x, y);
            AppStates::OnEvent(event);
            RunFrame();

            return event.IsHandled();
        }

        static void MoveMouse(const Widget& widget) {
            const Vec2f middle = (widget.GetBox().Min + widget.GetBox().Max) * 0.5f;
            Send(MouseMovedEvent({ middle.X * 0.5f, 540.0f - middle.Y * 0.5f }));
        }

        Ref<MenuPage> Page = Push();
        Screen& Menu = Page->AddScreen();
        Scroll& Area = Menu.Add<Scroll>();
    };
}

TEST_SUITE("Scrolling by hand") {
    TEST_CASE("The wheel moves what the mouse is over, and the game doesn't get it, also at the end") {
        ScrolledMenu game;
        Panel& inside = game.Area.Add<Panel>();
        inside.Width = 200.0f;
        inside.Height = 320.0f;
        game.RunFrame();
        CHECK_FALSE(game.TurnWheel(0.0f, -1.0f));
        CHECK(game.GetScrolled(game.Area, inside) == 0.0f);

        game.MoveMouse(game.Area);
        CHECK(game.TurnWheel(0.0f, -1.0f));
        CHECK(game.GetScrolled(game.Area, inside) == 50.0f);
        CHECK(game.TurnWheel(0.0f, -5.0f));
        CHECK(game.TurnWheel(0.0f, -1.0f));
        CHECK(game.GetScrolled(game.Area, inside) == 120.0f);
        CHECK(game.TurnWheel(0.0f, 0.5f));
        CHECK(game.GetScrolled(game.Area, inside) == 95.0f);
    }

    TEST_CASE("Over a panel with a background the game doesn't get the wheel, and beside it it does") {
        ScrolledMenu game;
        Panel& panel = game.Menu.Add<Panel>();
        panel.Place = Place::BottomRight;
        panel.Width = panel.Height = 100.0f;
        game.RunFrame();
        game.MoveMouse(panel);
        CHECK_FALSE(game.TurnWheel(0.0f, 1.0f));
        panel.Back.Color = Vec4f(1.0f, 1.0f, 1.0f, 1.0f);
        game.RunFrame();
        CHECK(game.TurnWheel(0.0f, 1.0f));
    }

    TEST_CASE("One inside another goes to its end first, and what only goes sideways follows a plain wheel") {
        ScrolledMenu game;
        Column& column = game.Area.Add<Column>();
        Scroll& inner = column.Add<Scroll>();
        inner.Direction = ScrollDirection::Vertical;
        inner.Width = inner.Height = 200.0f;
        inner.WheelStep = 50.0f;
        Panel& inside = inner.Add<Panel>();
        inside.Width = inside.Height = 240.0f;
        Panel& after = column.Add<Panel>();
        after.Width = after.Height = 200.0f;
        game.RunFrame();
        game.MoveMouse(game.Area);
        game.TurnWheel(0.0f, -1.0f);
        CHECK(game.GetScrolled(inner, inside) == 40.0f);
        CHECK(game.GetScrolled(game.Area, column) == 0.0f);
        game.TurnWheel(0.0f, -1.0f);
        CHECK(game.GetScrolled(game.Area, column) == 50.0f);

        inner.Direction = ScrollDirection::Horizontal;
        game.TurnWheel(0.0f, 10.0f);
        game.TurnWheel(0.0f, 10.0f);
        CHECK(game.GetScrolled(game.Area, column) == 0.0f);
        game.TurnWheel(0.0f, -0.5f);
        CHECK(inside.GetBox().Min.X == -25.0f);
        game.TurnWheel(0.5f, 0.0f);
        CHECK(inside.GetBox().Min.X == 0.0f);
    }

    TEST_CASE("Below a state that blocks everything nothing scrolls") {
        ScrolledMenu game;
        Panel& inside = game.Area.Add<Panel>();
        inside.Width = inside.Height = 900.0f;
        game.RunFrame();
        game.MoveMouse(game.Area);
        game.Push();
        game.RunFrame();
        CHECK_FALSE(game.TurnWheel(0.0f, -1.0f));
        CHECK(game.GetScrolled(game.Area, inside) == 0.0f);
    }
}
