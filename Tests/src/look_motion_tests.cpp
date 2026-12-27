#include <doctest/doctest.h>

#include <optional>

#include <Thane.h>

#include "focused_page.h"

using namespace Thane;

namespace {
    const Vec4f s_Black = { 0.0f, 0.0f, 0.0f, 1.0f };
    const Vec4f s_White = Vec4f(1.0f);

    struct Tag : Button {
        using Widget::GetLook;

        Vec4f GetColor() const { return Back.GetOver(GetLook().Back).Color.value_or(Vec4f()); }
    };

    struct Words : Label {
        using Widget::GetLook;
    };

    struct Icon : Picture {
        using Widget::GetLook;
    };

    Look MakeTagLook(float seconds) {
        Look look;
        look.Back.Color = s_Black;
        look.Padding = Vec2f();
        look.TextSize = 10.0f;
        look.TextColor = s_Black;
        look.Disabled.Back.Color = s_White;
        look.Disabled.Padding = Vec2f(20.0f, 10.0f);
        look.Disabled.TextSize = 30.0f;
        look.Disabled.TextColor = s_White;
        look.ChangeSeconds = seconds;

        return look;
    }

    struct Page {
        explicit Page(const Look& look = MakeTagLook(1.0f)) {
            Window.Style = CreateRef<UIStyle>();
            Window.Style.Get()->SetLook("Tag", look);
            Text.Text = "Play";
            RunFrame(0.0f);
        }

        void RunFrame(float seconds, bool standsStill = false) {
            if (standsStill)
                Window.StandStill(seconds);
            else
                Window.Update(seconds);
            Window.LayOut({ 1000.0f, 500.0f });
        }

        void TurnOff() {
            Shown.IsEnabled = false;
            RunFrame(0.0f);
        }

        Screen Window;
        Tag& Shown = Window.Add<Tag>();
        Words& Text = Shown.Add<Words>();
    };
}

TEST_SUITE("Looks over time") {
    TEST_CASE("From one state to the next the colors and sizes go over in the time of the look, and what is in it follows") {
        Page page;
        CHECK(page.Shown.GetColor() == s_Black);
        const float before = page.Shown.GetBox().GetSize().X - page.Text.GetBox().GetSize().X;

        page.TurnOff();
        CHECK(page.Shown.GetColor() == s_Black);
        page.RunFrame(0.25f);
        CHECK(page.Shown.GetColor() == Vec4f(0.25f, 0.25f, 0.25f, 1.0f));
        CHECK(page.Shown.GetLook().Padding == Vec2f(5.0f, 2.5f));
        CHECK(page.Shown.GetBox().GetSize().X - page.Text.GetBox().GetSize().X == doctest::Approx(before + 10.0f));
        CHECK(page.Text.GetLook().TextSize == 15.0f);
        CHECK(page.Text.GetLook().TextColor == Vec4f(0.25f, 0.25f, 0.25f, 1.0f));

        page.RunFrame(2.0f);
        CHECK(page.Shown.GetColor() == s_White);
        CHECK(page.Text.GetLook().TextSize == 30.0f);
    }

    TEST_CASE("Text that only one of two looks has a color and a size for goes over as well, there and back") {
        Look look = MakeTagLook(1.0f);
        look.TextColor = std::nullopt;
        look.TextSize = std::nullopt;
        look.Disabled.TextColor = s_Black;
        look.Disabled.TextSize = 64.0f;
        Page page(look);
        REQUIRE(page.Text.GetLook().TextColor == s_White);
        REQUIRE(page.Text.GetLook().TextSize == 32.0f);

        page.TurnOff();
        CHECK(page.Text.GetLook().TextColor == s_White);
        page.RunFrame(0.25f);
        CHECK(page.Text.GetLook().TextColor == Vec4f(0.75f, 0.75f, 0.75f, 1.0f));
        CHECK(page.Text.GetLook().TextSize == 40.0f);
        page.RunFrame(1.0f);
        CHECK(page.Text.GetLook().TextColor == s_Black);

        page.Shown.IsEnabled = true;
        page.RunFrame(0.0f);
        CHECK(page.Text.GetLook().TextColor == s_Black);
        page.RunFrame(0.25f);
        CHECK(page.Text.GetLook().TextColor == Vec4f(0.25f, 0.25f, 0.25f, 1.0f));
        CHECK(page.Text.GetLook().TextSize == 56.0f);
    }

    TEST_CASE("Text that is off already follows the button around it") {
        Page page;
        page.Text.IsEnabled = false;
        page.RunFrame(0.0f);
        page.RunFrame(2.0f);

        page.TurnOff();
        page.RunFrame(0.25f);
        CHECK(page.Text.GetLook().TextColor == Vec4f(0.25f, 0.25f, 0.25f, 1.0f));
    }

    TEST_CASE("A part takes the time and the ease that its look doesn't have from the widget around it") {
        Look look = MakeTagLook(1.0f);
        look.Ease = Ease::InQuad;
        Look part;
        part.Fill.Color = s_White;
        part.Disabled.Fill.Color = s_Black;

        float seconds = 0.5f, shown = 0.75f;
        SUBCASE("Neither") {}
        SUBCASE("Its own ease") {
            part.Ease = Ease::Linear;
            shown = 0.5f;
        }
        SUBCASE("Its own time") {
            part.ChangeSeconds = 2.0f;
            seconds = 1.0f;
        }
        SUBCASE("At once") {
            part.ChangeSeconds = 0.0f;
            shown = 0.0f;
        }

        Page page(look);
        page.Window.Style.Get()->SetLook("Icon", part);
        const Icon& icon = page.Shown.Add<Icon>();
        page.RunFrame(0.0f);
        page.TurnOff();
        page.RunFrame(seconds);
        CHECK(icon.GetLook().Fill.Color == Vec4f(shown, shown, shown, 1.0f));
    }

    TEST_CASE("Back in the middle it turns around from the color that is seen") {
        Page page;
        page.TurnOff();
        page.RunFrame(0.5f);
        page.Shown.IsEnabled = true;
        page.RunFrame(0.0f);
        CHECK(page.Shown.GetColor().X == 0.5f);

        page.RunFrame(0.5f);
        CHECK(page.Shown.GetColor().X == 0.25f);
        page.RunFrame(0.5f);
        CHECK(page.Shown.GetColor() == s_Black);
    }

    TEST_CASE("It has the ease of the look, and one that goes past its end makes no color less than nothing") {
        Look look = MakeTagLook(1.0f);
        SUBCASE("Eased") {
            look.Ease = Ease::InQuad;
            Page page(look);
            page.TurnOff();
            page.RunFrame(0.5f);
            CHECK(page.Shown.GetColor().X == 0.25f);
        }
        SUBCASE("Past its end") {
            look.Ease = Ease::InBack;
            Page page(look);
            page.TurnOff();
            page.RunFrame(0.25f);
            CHECK(page.Shown.GetColor() == s_Black);
            CHECK(page.Shown.GetLook().Padding == Vec2f());
        }
    }

    TEST_CASE("In a pause it goes on, so a menu over it still lights up") {
        Page page;
        page.TurnOff();
        page.RunFrame(0.5f, true);
        CHECK(page.Shown.GetColor().X == 0.5f);
    }

    TEST_CASE("At once: without a time, when it wasn't seen before, and when its style changes") {
        SUBCASE("Without a time") {
            Page page(MakeTagLook(0.0f));
            page.TurnOff();
            CHECK(page.Shown.GetColor() == s_White);
        }
        SUBCASE("Added") {
            Page page;
            Tag& added = page.Window.Add<Tag>();
            added.IsEnabled = false;
            page.RunFrame(0.0f);
            CHECK(added.GetColor() == s_White);
        }
        SUBCASE("Shown again") {
            Page page;
            page.Shown.IsShown = false;
            page.RunFrame(0.0f);
            page.Shown.IsShown = true;
            page.TurnOff();
            CHECK(page.Shown.GetColor() == s_White);
        }
        SUBCASE("Another style") {
            Page page;
            Look other = MakeTagLook(1.0f);
            other.Back.Color = Vec4f(0.5f);
            page.Window.Style.Get()->SetLook("Tag", other);
            page.RunFrame(0.0f);
            CHECK(page.Shown.GetColor() == Vec4f(0.5f));
        }
    }

    TEST_CASE("A box that isn't there in one state fades in, and another sprite is there at once") {
        Look look = MakeTagLook(1.0f);
        SUBCASE("A box") {
            Look words;
            words.Disabled.Back.Color = s_White;
            words.ChangeSeconds = 1.0f;
            Page page(look);
            page.Window.Style.Get()->SetLook("Words", words);
            page.RunFrame(0.0f);
            CHECK_FALSE(page.Text.GetLook().Back.Color);

            page.TurnOff();
            page.RunFrame(0.5f);
            CHECK(page.Text.GetLook().Back.Color == Vec4f(1.0f, 1.0f, 1.0f, 0.5f));
        }
        SUBCASE("The same sprite") {
            look.Back.Color = std::nullopt;
            look.Back.Sprite = CreateRef<Sprite>();
            look.Disabled.Back.Color = s_Black;
            Page page(look);
            page.TurnOff();
            page.RunFrame(0.25f);
            CHECK(page.Shown.GetColor() == Vec4f(0.75f, 0.75f, 0.75f, 1.0f));
        }
        SUBCASE("Another sprite") {
            const Ref<Sprite> other = CreateRef<Sprite>();
            look.Back.Sprite = CreateRef<Sprite>();
            look.Disabled.Back.Sprite = other;
            Page page(look);
            page.TurnOff();
            CHECK(page.Shown.GetLook().Back.Sprite.Get() == other);
            CHECK(page.Shown.GetColor() == s_White);
        }
    }

    TEST_CASE("The first focus of a menu is there at once, and the next one fades in") {
        FocusedPage page;
        Look look;
        look.Back.Color = s_Black;
        look.Focused.Back.Color = s_White;
        look.ChangeSeconds = 1.0f;
        page.Window.Style = CreateRef<UIStyle>();
        page.Window.Style.Get()->SetLook("Tag", look);

        Tag& first = page.Window.Add<Tag>();
        Tag& second = page.Window.Add<Tag>();
        first.Width = first.Height = second.Width = second.Height = 50.0f;
        second.Offset = { 200.0f, 0.0f };
        page.RunFrame();
        CHECK(first.GetColor() == s_White);

        page.Window.GetFocus().Move(Side::Right);
        page.RunFrame();
        page.Window.Update(0.5f);
        page.Window.LayOut({ 1000.0f, 500.0f });
        CHECK(first.GetColor().X == 0.5f);
        CHECK(second.GetColor().X == 0.5f);
    }
}
