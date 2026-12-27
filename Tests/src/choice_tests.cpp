#include <doctest/doctest.h>

#include <vector>

#include <Thane.h>

#include "clicked_page.h"
#include "error_log.h"
#include "played_script.h"

using namespace Thane;

namespace {
    struct ChoicePage : ClickedPage {
        ChoicePage() {
            Quality.Options = { "Low", "Medium, and a bit more", "High" };
            Quality.OnChange = [this](size_t option) { Told.push_back(option); };
            RunFrame();
        }

        void ClickArrow(const std::string& name) { Click(Window.Get<Button>(name)); }

        Choice& Quality = Window.Add<Choice>("Quality");
        std::vector<size_t> Told;
    };
}

TEST_SUITE("Choice") {
    TEST_CASE("Its arrows go to the next option and the one before, and stay at the ends") {
        ChoicePage page;
        page.ClickArrow("ChoiceArrow1");
        CHECK(page.Quality.GetChosen() == 1);
        page.ClickArrow("ChoiceArrow1");
        page.ClickArrow("ChoiceArrow1");
        CHECK(page.Quality.GetChosen() == 2);
        page.ClickArrow("ChoiceArrow");
        CHECK(page.Told == std::vector<size_t> { 1, 2, 1 });

        page.Quality.Value = 0;
        page.RunFrame();
        page.ClickArrow("ChoiceArrow");
        CHECK(page.Quality.GetChosen() == 0);
        CHECK(page.Told.size() == 3);
        CHECK_FALSE(page.Window.Get<Button>("ChoiceArrow").IsEnabled.Get());
        CHECK(page.Window.Get<Button>("ChoiceArrow1").IsEnabled.Get());
    }

    TEST_CASE("An arrow with a sprite of its own is as big as that at once, unless its look says how big") {
        ChoicePage page;
        const Vec2f padding = { 3.0f, 4.0f };
        const auto measure = [&] {
            page.RunFrame();
            return page.Window.Get<Button>("ChoiceArrow1").GetBox().GetSize() - padding * 2.0f;
        };
        Look look;
        look.Padding = padding;
        look.Back.Sprite = Sprite::Create(nullptr, Recti { 0, 0, 50, 90 });
        const Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Button", look);
        page.Window.Style = style;
        const Vec2f sign = measure();
        CHECK(sign.X > 0.0f);
        CHECK(sign.X < 50.0f);

        look.Fill.Sprite = Sprite::Create(nullptr, Recti { 0, 0, 7, 5 });
        style->SetLook("ChoiceArrow.Right", look);
        CHECK(measure() == Vec2f(7.0f, 5.0f));

        look.Fill.PixelSize = 3.0f;
        style->SetLook("ChoiceArrow.Right", look);
        CHECK(measure() == Vec2f(21.0f, 15.0f));

        look.Size = { 4.0f, 2.0f };
        style->SetLook("ChoiceArrow.Right", look);
        CHECK(measure() == Vec2f(4.0f, 2.0f));
        CHECK(page.Window.Get<Button>("ChoiceArrow").GetBox().GetSize().Y == sign.Y + padding.Y * 2.0f);
    }

    TEST_CASE("The frame that a game gives its panels isn't around the option") {
        ChoicePage page;
        const Vec2f size = page.Quality.GetBox().GetSize();
        Look framed;
        framed.Padding = { 32.0f, 32.0f };
        page.Window.Style = CreateRef<UIStyle>();
        page.Window.Style.Get()->SetLook("Panel", framed);
        page.RunFrame();
        CHECK(page.Quality.GetBox().GetSize() == size);
    }

    TEST_CASE("It is as wide as its longest option, whichever is chosen") {
        ChoicePage page;
        const Vec2f size = page.Quality.GetBox().GetSize();
        for (size_t option : { 1, 2 }) {
            page.Quality.Value = option;
            page.RunFrame();
            CHECK(page.Quality.GetBox().GetSize() == size);
        }

        page.Quality.Options[1] = "Mid";
        page.RunFrame();
        CHECK(page.Quality.GetBox().GetSize().X < size.X);
    }

    TEST_CASE("As tabs each option is a button, and the chosen one has that state") {
        ChoicePage page;
        page.Quality.AsTabs = true;
        page.RunFrame();
        page.Click(page.Window.Get<Button>("ChoiceTab2"));
        CHECK(page.Quality.GetChosen() == 2);
        page.Click(page.Window.Get<Button>("ChoiceTab2"));
        CHECK(page.Told == std::vector<size_t> { 2 });

        page.Quality.AsTabs = false;
        page.RunFrame();
        page.ClickArrow("ChoiceArrow");
        CHECK(page.Quality.GetChosen() == 1);
    }

    TEST_CASE("With a function for its value it shows what the game says") {
        ChoicePage page;
        size_t quality = 1;
        page.Quality.Value = [&] { return quality; };
        page.RunFrame();
        CHECK(page.Quality.GetChosen() == 1);

        page.ClickArrow("ChoiceArrow1");
        CHECK(page.Told == std::vector<size_t> { 2 });
        CHECK(page.Quality.GetChosen() == 1);
    }

    TEST_CASE("Without the script that answers for its value a click changes nothing") {
        ChoicePage page;
        PlayedScript player;
        player.Run([&] { page.Quality.Value = [] { return (size_t)1; }; });
        page.RunFrame();
        player.Remove();
        page.RunFrame();
        page.ClickArrow("ChoiceArrow1");
        CHECK(page.Told.empty());
        CHECK(page.Quality.GetChosen() == 1);
    }

    TEST_CASE("Options can change in a click, and none or a value past them are fine") {
        ChoicePage page;
        ErrorLog errors;
        page.Quality.OnChange = [&](size_t) { page.Quality.Options = { "Only" }; };
        page.ClickArrow("ChoiceArrow1");
        CHECK(page.Quality.GetChosen() == 0);
        CHECK_FALSE(page.Window.Get<Button>("ChoiceArrow1").IsEnabled.Get());

        for (bool asTabs : { false, true }) {
            page.Quality.AsTabs = asTabs;
            page.Quality.Options.clear();
            page.RunFrame();
            CHECK(page.Quality.GetChosen() == 0);
            page.Quality.Options = { "One", "Two" };
            page.Quality.Value = 9;
            page.RunFrame();
            CHECK(page.Quality.GetChosen() == 1);
        }
        CHECK(errors.Errors.empty());
    }
}
