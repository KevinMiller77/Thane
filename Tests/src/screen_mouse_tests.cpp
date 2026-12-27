#include <doctest/doctest.h>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

using namespace Thane;

namespace {
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };
    const Vec4f s_Green = { 0.0f, 1.0f, 0.0f, 1.0f };
    const Vec4f s_Blue = { 0.0f, 0.0f, 1.0f, 1.0f };

    constexpr MouseCode s_Left = MouseCode::ButtonLeft;
    constexpr MouseCode s_Right = MouseCode::ButtonRight;

    struct Key : Widget {
        using Widget::GetLook;

        bool IsOn = false;
        int Presses = 0;
        std::function<void()> WhenPressed;

        bool TakesDrag = false;
        std::vector<float> Drags;
        std::function<void()> WhenDragged;
        int DragEnds = 0;

    protected:
        bool CanFocus() const override { return true; }
        bool IsChosen() const override { return IsOn; }

        void OnPress() override {
            Presses++;
            if (WhenPressed)
                WhenPressed();
        }

        bool OnDrag(const Vec2f& place) override {
            if (TakesDrag)
                Drags.push_back(place.X);
            if (WhenDragged)
                WhenDragged();
            return TakesDrag;
        }

        void OnDragEnd() override { DragEnds++; }
    };

    struct Part : Label {
        using Widget::GetLook;
    };

    struct Page {
        Page() { RunFrame(); }

        template<typename T>
        T& Add(float left, float width, Widget* parent = nullptr) {
            T& widget = (parent ? *parent : Window).Add<T>();
            widget.Place = Place::BottomLeft;
            widget.Offset = { left, 0.0f };
            widget.Width = width;
            widget.Height = 100.0f;
            RunFrame();

            return widget;
        }

        bool PointAt(float x, bool isCovered = false) { return Window.GetMouse().MoveTo(Vec2f(x, 50.0f), isCovered); }
        bool Press(MouseCode button = s_Left) { return Window.GetMouse().Press(button); }
        void Release(MouseCode button = s_Left) { Window.GetMouse().Release(button); }

        bool Click(float x, MouseCode button = s_Left) {
            PointAt(x);
            const bool isTaken = Press(button);
            Release(button);

            return isTaken;
        }

        void RunFrame() {
            Window.Update(0.0f);
            Window.LayOut({ 1000.0f, 100.0f });
        }

        Screen Window;
    };
}

TEST_SUITE("Mouse on a screen") {
    TEST_CASE("A click is a press and a release over the same widget") {
        Page page;
        Key& key = page.Add<Key>(100.0f, 100.0f);
        CHECK(page.Click(150.0f));
        CHECK(key.Presses == 1);
        CHECK(page.Click(150.0f));
        CHECK(key.Presses == 2);

        CHECK_FALSE(page.Click(50.0f));
        CHECK_FALSE(page.Click(200.0f));

        page.PointAt(150.0f);
        page.Press();
        page.PointAt(250.0f);
        page.Release();
        CHECK(key.Presses == 2);

        page.PointAt(50.0f);
        page.Press();
        page.PointAt(150.0f);
        page.Release();
        CHECK(key.Presses == 2);

        page.Press();
        page.PointAt(250.0f);
        page.PointAt(150.0f);
        page.Release();
        CHECK(key.Presses == 3);
    }

    TEST_CASE("No click when the widget goes, is hidden or is turned off while it is pressed") {
        Page page;
        Key& key = page.Add<Key>(0.0f, 100.0f);
        page.PointAt(50.0f);
        page.Press();
        SUBCASE("Removed") { key.Remove(); }
        SUBCASE("Hidden") { key.IsShown = false; }
        SUBCASE("Off") { key.IsEnabled = false; }
        SUBCASE("The whole screen") { page.Window.Close(); }
        SUBCASE("Canceled") { page.Window.GetMouse().CancelPresses(); }
        page.Release();
        CHECK(key.Presses == 0);
        CHECK_FALSE(page.Window.GetMouse().HoldsMouse());
    }

    TEST_CASE("In its click a widget can remove itself, or turn itself off against a second click") {
        Page page;
        Key& off = page.Add<Key>(0.0f, 100.0f);
        off.WhenPressed = [&] { off.IsEnabled = false; };
        page.Click(50.0f);
        CHECK(page.Click(50.0f));
        CHECK(off.Presses == 1);

        Key& removed = page.Add<Key>(200.0f, 100.0f);
        removed.WhenPressed = [&] { removed.Remove(); };
        page.Click(250.0f);
        CHECK_FALSE(page.Click(250.0f));
        page.RunFrame();
        CHECK_FALSE(page.Click(250.0f));
    }

    TEST_CASE("The one in front takes the press, a label lets it through, and a panel only with a background") {
        Page page;
        Key& back = page.Add<Key>(0.0f, 100.0f);
        page.Add<Label>(0.0f, 100.0f);
        page.Click(50.0f);
        CHECK(back.Presses == 1);

        Panel& panel = page.Add<Panel>(0.0f, 100.0f);
        page.Click(50.0f);
        CHECK(back.Presses == 2);

        panel.Back.Color = Vec4f(1.0f, 1.0f, 1.0f, 0.0f);
        page.Click(50.0f);
        CHECK(back.Presses == 3);

        panel.Back.Color = s_Red;
        CHECK(page.Click(50.0f));
        CHECK(back.Presses == 3);

        panel.Opacity = 0.0f;
        page.Click(50.0f);
        CHECK(back.Presses == 4);

        Key& front = page.Add<Key>(0.0f, 100.0f);
        page.Click(50.0f);
        CHECK(front.Presses == 1);
        CHECK(back.Presses == 4);
    }

    TEST_CASE("What is in a widget belongs to it, also where it sticks out") {
        Page page;
        Key& key = page.Add<Key>(0.0f, 100.0f);
        Panel& inside = page.Add<Panel>(0.0f, 200.0f, &key);
        inside.Back.Color = s_Red;
        page.Add<Label>(0.0f, 50.0f, &inside);
        page.Click(25.0f);
        page.Click(150.0f);
        CHECK(key.Presses == 2);

        Key& inner = page.Add<Key>(0.0f, 50.0f, &key);
        page.Click(25.0f);
        CHECK(inner.Presses == 1);
        CHECK(key.Presses == 2);
    }

    TEST_CASE("One that isn't laid out yet can't be pressed, and neither can a hidden screen") {
        Page page;
        Key& key = page.Window.Add<Key>();
        key.Width = key.Height = 100.0f;
        CHECK_FALSE(page.Click(0.0f));

        page.RunFrame();
        page.Window.IsShown = false;
        CHECK_FALSE(page.Click(50.0f));
        CHECK(key.Presses == 0);
    }

    TEST_CASE("The states follow the mouse, for a widget and its parts") {
        Look look;
        look.Back.Color = Vec4f();
        look.Focused.Back.Color = s_Green;
        look.Pressed.Back.Color = s_Red;
        look.Disabled.Back.Color = s_Blue;

        Page page;
        page.Window.Style = CreateRef<UIStyle>();
        page.Window.Style.Get()->SetLook("Key", look);
        page.Window.Style.Get()->SetLook("Label", look);
        Key& key = page.Add<Key>(0.0f, 100.0f);
        Part& part = page.Add<Part>(0.0f, 100.0f, &key);
        const auto checkColor = [&](const Vec4f& color) {
            page.RunFrame();
            CHECK(key.GetLook().Back.Color == color);
            CHECK(part.GetLook().Back.Color == color);
        };

        checkColor(Vec4f());
        page.PointAt(50.0f);
        checkColor(s_Green);
        page.Press();
        checkColor(s_Red);
        page.PointAt(500.0f);
        checkColor(s_Green);
        page.PointAt(50.0f);
        checkColor(s_Red);
        page.Release();
        checkColor(s_Green);

        key.IsEnabled = false;
        checkColor(s_Blue);
        page.PointAt(50.0f, true);
        key.IsEnabled = true;
        checkColor(Vec4f());
    }

    TEST_CASE("On a widget that is chosen, Focused still wins over Chosen") {
        Look look;
        look.Chosen.Back.Color = s_Blue;
        look.Focused.Back.Color = s_Green;

        Page page;
        page.Window.Style = CreateRef<UIStyle>();
        page.Window.Style.Get()->SetLook("Key", look);
        Key& key = page.Add<Key>(0.0f, 100.0f);
        key.IsOn = true;
        page.RunFrame();
        CHECK(key.GetLook().Back.Color == s_Blue);

        page.PointAt(50.0f);
        page.RunFrame();
        CHECK(key.GetLook().Back.Color == s_Green);
    }

    TEST_CASE("A widget that drags is told each place until it is let go, also outside, and that is no click") {
        Page page;
        Key& key = page.Add<Key>(0.0f, 100.0f);
        Key& other = page.Add<Key>(100.0f, 100.0f);
        key.TakesDrag = true;
        page.PointAt(10.0f);
        page.Press();
        page.PointAt(150.0f);
        CHECK(page.Window.GetMouse().GetPointed() != &other);
        CHECK(page.Window.GetMouse().IsPressed(key));
        page.PointAt(50.0f, true);
        CHECK(key.Drags == std::vector<float> { 10.0f, 150.0f, 50.0f });

        SUBCASE("Let go") { page.Release(); }
        SUBCASE("Canceled") { page.Window.GetMouse().CancelPresses(); }
        SUBCASE("Turned off") {
            key.IsEnabled = false;
            page.PointAt(50.0f);
        }
        CHECK(key.DragEnds == 1);
        CHECK(key.Presses == 0);
        CHECK_FALSE(page.Window.GetMouse().HoldsMouse());

        page.PointAt(60.0f);
        CHECK(key.Drags.size() == 3);
    }

    TEST_CASE("What a drag tells the game at the press may end it, and it is still told that") {
        Page page;
        Key& key = page.Add<Key>(0.0f, 100.0f);
        key.TakesDrag = true;
        int ends = 1;
        SUBCASE("Closed") { key.WhenDragged = [&] { page.Window.Close(); }; }
        SUBCASE("Canceled") { key.WhenDragged = [&] { page.Window.GetMouse().CancelPresses(); }; }
        SUBCASE("Removed") {
            key.WhenDragged = [&] { key.Remove(); };
            ends = 0;
        }
        page.Click(50.0f);
        CHECK(key.DragEnds == ends);
        CHECK(key.Presses == 0);
        CHECK_FALSE(page.Window.GetMouse().HoldsMouse());
    }

    TEST_CASE("OnHover is told once on the way in and once on the way out, on any widget") {
        Page page;
        std::string told;
        const auto listen = [&](Widget& widget, const std::string& name) {
            widget.OnHover = [&told, name](bool isHovered) { told += name + (isHovered ? "+ " : "- "); };
        };
        Panel& panel = page.Add<Panel>(0.0f, 300.0f);
        Label& label = page.Add<Label>(0.0f, 100.0f, &panel);
        Key& key = page.Add<Key>(100.0f, 100.0f, &panel);
        listen(panel, "Panel");
        listen(label, "Label");
        listen(key, "Key");

        page.PointAt(50.0f);
        page.PointAt(60.0f);
        CHECK(std::exchange(told, "") == "Label+ Panel+ ");
        page.PointAt(150.0f);
        CHECK(std::exchange(told, "") == "Label- Key+ ");
        page.PointAt(250.0f);
        CHECK(std::exchange(told, "") == "Key- ");
        page.PointAt(250.0f, true);
        CHECK(std::exchange(told, "") == "Panel- ");

        page.PointAt(50.0f);
        told.clear();
        label.OnHover = [&](bool) { panel.Remove(); };
        page.PointAt(500.0f);
        CHECK(told.empty());
    }

    TEST_CASE("A press leaves the picture in a button hovered, and nothing beside the button is") {
        Page page;
        std::string told;
        Key& key = page.Add<Key>(0.0f, 100.0f);
        Label& inside = page.Add<Label>(0.0f, 50.0f, &key);
        Label& beside = page.Add<Label>(100.0f, 100.0f);
        inside.OnHover = [&](bool isHovered) { told += isHovered ? "Inside+ " : "Inside- "; };
        beside.OnHover = [&](bool isHovered) { told += isHovered ? "Beside+ " : "Beside- "; };

        page.PointAt(20.0f);
        page.Press();
        page.PointAt(30.0f);
        CHECK(std::exchange(told, "") == "Inside+ ");
        page.PointAt(150.0f);
        CHECK(std::exchange(told, "") == "Inside- ");
        page.Release();
        page.PointAt(150.0f);
        CHECK(told == "Beside+ ");
    }

    TEST_CASE("Other buttons go through, unless the widget or one around it has OnOtherClick") {
        Page page;
        std::vector<MouseCode> clicks;
        Panel& slot = page.Add<Panel>(0.0f, 100.0f);
        slot.Back.Color = s_Red;
        Key& key = page.Add<Key>(0.0f, 100.0f, &slot);
        CHECK_FALSE(page.Click(50.0f, s_Right));

        slot.OnOtherClick = [&](MouseCode button) { clicks.push_back(button); };
        CHECK(page.Click(50.0f, s_Right));
        CHECK(clicks == std::vector<MouseCode> { s_Right });
        CHECK(key.Presses == 0);

        page.PointAt(50.0f);
        page.Press(s_Right);
        page.PointAt(500.0f);
        page.Release(s_Right);
        CHECK(clicks.size() == 1);

        Panel& front = page.Add<Panel>(0.0f, 100.0f);
        front.Back.Color = s_Red;
        CHECK_FALSE(page.Click(50.0f, s_Right));
    }
}
