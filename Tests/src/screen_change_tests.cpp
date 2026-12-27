#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <Thane.h>

#include "focused_page.h"

using namespace Thane;

namespace {
    struct SliderPage : FocusedPage {
        SliderPage() {
            Volume.OnChange = [this](float value) { Told.push_back(value); };
            Volume.OnRelease = [this] { Releases++; };
            AddButton("Below", 0.0f, 0.0f);
            RunFrame();
        }

        void Move(Side side) {
            Window.GetFocus().Move(side);
            RunFrame();
        }

        Slider& Volume = Window.Add<Slider>("Volume");
        std::vector<float> Told;
        int Releases = 0;
    };

    struct TabsPage : FocusedPage {
        TabsPage() {
            Tabs.Options = { "Sound", "Picture", "Keys" };
            AddButton("First", 0.0f, 0.0f);
            AddButton("Second", 200.0f, 0.0f);
            RunFrame();
        }

        std::string GoToPage(bool isForward) {
            Window.GetFocus().GoToPage(isForward);
            RunFrame();
            return GetFocused();
        }

        Choice& Tabs = Window.Add<Choice>();
    };
}

TEST_SUITE("Changing by keys") {
    TEST_CASE("Left and right change a slider, up and down leave it") {
        SliderPage page;
        page.Volume.Value = 0.5f;
        page.Move(Side::Right);
        page.Move(Side::Left);
        page.Move(Side::Left);
        REQUIRE(page.Told.size() == 3);
        CHECK(page.Told[0] == doctest::Approx(0.55f));
        CHECK(page.Told[2] == doctest::Approx(0.45f));
        CHECK(page.GetFocused() == "Slider");

        page.Move(Side::Bottom);
        CHECK(page.GetFocused() == "Below");
        CHECK(page.Told.size() == 3);
    }

    TEST_CASE("Each step of a slider is reached from both sides, and also its end") {
        SliderPage page;
        page.Volume.Max = 10.0f;
        SUBCASE("Upwards") {
            page.Volume.Step = 3.0f;
            for (int i = 0; i < 5; i++)
                page.Move(Side::Right);
            CHECK(page.Told == std::vector<float> { 3.0f, 6.0f, 9.0f, 10.0f });
            for (int i = 0; i < 5; i++)
                page.Move(Side::Left);
            CHECK(page.Told == std::vector<float> { 3.0f, 6.0f, 9.0f, 10.0f, 9.0f, 6.0f, 3.0f, 0.0f });
        }
        SUBCASE("From between two steps") {
            page.Volume.Step = 3.0f;
            page.Volume.Value = 4.0f;
            page.Move(Side::Left);
            page.Volume.Value = 4.0f;
            page.Window.GetFocus().EndMove();
            page.Volume.Value = 4.0f;
            page.Move(Side::Right);
            CHECK(page.Told == std::vector<float> { 3.0f, 6.0f });
        }
        SUBCASE("From the larger end to the smaller one") {
            page.Volume.Min = 10.0f;
            page.Volume.Max = 0.0f;
            page.Volume.Step = 4.0f;
            page.Volume.Value = 10.0f;
            for (int i = 0; i < 4; i++)
                page.Move(Side::Right);
            CHECK(page.Told == std::vector<float> { 6.0f, 2.0f, 0.0f });
        }
        SUBCASE("How far a key goes without steps") {
            page.Volume.KeyStep = 0.25f;
            page.Move(Side::Right);
            CHECK(page.Told == std::vector<float> { 2.5f });
        }
    }

    TEST_CASE("OnRelease comes once, however the key ends") {
        SliderPage page;
        page.Move(Side::Right);
        page.Move(Side::Right);
        CHECK(page.Releases == 0);

        SUBCASE("Let go") { page.Window.GetFocus().EndMove(); }
        SUBCASE("Goes on to another widget") { page.Move(Side::Bottom); }
        SUBCASE("Turned off") {
            page.Volume.IsEnabled = false;
            page.RunFrame();
        }
        SUBCASE("Another screen is active") { page.Window.GetFocus().SetActive(false); }
        SUBCASE("Its screen closes") { page.Window.Close(); }
        page.Window.GetFocus().EndMove();
        CHECK(page.Releases == 1);
        CHECK(page.Told.size() == 2);
    }

    TEST_CASE("While a key is held a slider shows the player's value, and then the game's") {
        SliderPage page;
        page.Volume.Value = [] { return 0.5f; };
        page.RunFrame();
        page.Move(Side::Right);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.55f));
        page.Window.GetFocus().EndMove();
        page.RunFrame();
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.5f));
    }

    TEST_CASE("What the game sets in OnChange counts with keys too") {
        SliderPage page;
        page.Volume.Value = 0.45f;
        page.Volume.OnChange = [&](float value) {
            page.Told.push_back(value);
            page.Volume.Value = std::min(value, 0.5f);
        };
        for (int i = 0; i < 3; i++)
            page.Move(Side::Right);
        CHECK(page.Volume.Value.Get() == 0.5f);
        CHECK(page.Told.size() == 2);

        page.Move(Side::Left);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.45f));
    }

    TEST_CASE("A slider that removes itself or its screen while it changes is told nothing more") {
        SliderPage page;
        SUBCASE("Itself") { page.Volume.OnChange = [&](float) { page.Volume.Remove(); }; }
        SUBCASE("Its screen") { page.Volume.OnChange = [&](float) { page.Window.Close(); }; }
        page.Window.GetFocus().Move(Side::Right);
        page.Window.GetFocus().EndMove();
        CHECK(page.Releases == 0);
    }

    TEST_CASE("Left and right change a choice, and stay on it at its ends") {
        FocusedPage page;
        Choice& quality = page.Window.Add<Choice>();
        quality.Options = { "Low", "Medium", "High" };
        page.AddButton("Beside", 900.0f, 450.0f);
        SUBCASE("With arrows") {}
        SUBCASE("As tabs") { quality.AsTabs = true; }
        page.RunFrame();
        page.RunFrame();

        std::vector<size_t> told;
        quality.OnChange = [&](size_t option) { told.push_back(option); };
        for (Side side : { Side::Left, Side::Right, Side::Right, Side::Right, Side::Left })
            page.Window.GetFocus().Move(side);
        CHECK(told == std::vector<size_t> { 1, 2, 1 });
        CHECK(page.GetFocused() == "Choice");
    }

    TEST_CASE("The shoulder buttons turn the pages, wherever the focus is") {
        TabsPage page;
        page.Tabs.AsTabs = true;
        page.RunFrame();
        page.Window.GetFocus().Move(Side::Bottom);
        CHECK(page.GetFocused() == "Second");

        CHECK(page.GoToPage(true) == "Second");
        CHECK(page.Tabs.GetChosen() == 1);
        CHECK(page.GoToPage(false) == "Second");
        CHECK(page.Tabs.GetChosen() == 0);

        ScreenFocus::UseMouse();
        page.GoToPage(true);
        CHECK(page.Tabs.GetChosen() == 1);
    }

    TEST_CASE("Without tabs, Tab goes to the next widget in the order in which they were added") {
        TabsPage page;
        SUBCASE("Arrows are no tabs") {}
        SUBCASE("Tabs that are off") {
            page.Tabs.AsTabs = true;
            page.Tabs.IsEnabled = false;
            page.Tabs.CanFocusWhenOff = true;
        }
        page.RunFrame();
        CHECK(page.GetFocused() == "Choice");
        CHECK(page.GoToPage(true) == "First");
        CHECK(page.GoToPage(true) == "Second");
        CHECK(page.GoToPage(true) == "Second");
        page.Window.GoesAround = true;
        CHECK(page.GoToPage(true) == "Choice");
        CHECK(page.GoToPage(false) == "Second");
        CHECK(page.GoToPage(false) == "First");
        CHECK(page.Tabs.GetChosen() == 0);
    }
}
