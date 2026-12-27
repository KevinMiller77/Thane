#include <doctest/doctest.h>

#include <functional>

#include <Thane.h>

using namespace Thane;

namespace {
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };
    const Vec4f s_Green = { 0.0f, 1.0f, 0.0f, 1.0f };
    const Vec4f s_Blue = { 0.0f, 0.0f, 1.0f, 1.0f };

    constexpr MouseCode s_Left = MouseCode::ButtonLeft;

    struct Key : Widget {
        using Widget::GetLook;

        int Presses = 0;
        std::function<void()> WhenPressed;

    protected:
        bool CanFocus() const override { return true; }

        void OnPress() override {
            Presses++;
            if (WhenPressed)
                WhenPressed();
        }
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
}
