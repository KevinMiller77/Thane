#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "played_page.h"

using namespace Thane;

namespace {
    struct SliderPage : PlayedPage {
        SliderPage() {
            Volume.OnChange = [this](float value) { Told.push_back(value); };
            Volume.OnRelease = [this] { Releases++; };
            AddButton("Below", 0.0f, 0.0f);
            RunFrame(2);
        }

        Slider& Volume = Window.Add<Slider>("Volume");
        std::vector<float> Told;
        int Releases = 0;
    };

    struct Dial : Widget {
        int Turns = 0;

    protected:
        bool CanFocus() const override { return true; }
        bool ChangesSideways() const override { return true; }

        bool OnMove(Side side) override {
            Turns++;
            return true;
        }
    };

    struct TabsPage : PlayedPage {
        TabsPage() {
            Tabs.Options = { "Sound", "Picture", "Keys" };
            AddButton("First", 0.0f, 0.0f);
            AddButton("Second", 200.0f, 0.0f);
            RunFrame(2);
        }

        std::string GoToPage(bool isForward) {
            PressGamepad(isForward ? GamepadCode::RightShoulder : GamepadCode::LeftShoulder);
            return GetFocused();
        }

        Choice& Tabs = Window.Add<Choice>();
    };
}

TEST_SUITE("Changing by keys") {
    TEST_CASE("Left and right change a slider, up and down leave it") {
        SliderPage page;
        page.Volume.Value = 0.5f;
        page.PressKey(KeyCode::Right);
        page.PressKey(KeyCode::Left);
        page.PressKey(KeyCode::Left);
        REQUIRE(page.Told.size() == 3);
        CHECK(page.Told[0] == doctest::Approx(0.55f));
        CHECK(page.Told[2] == doctest::Approx(0.45f));
        CHECK(page.GetFocused() == "Slider");

        page.PressKey(KeyCode::Down);
        CHECK(page.GetFocused() == "Below");
        CHECK(page.Told.size() == 3);
    }

    TEST_CASE("Each step of a slider is reached from both sides, and also its end") {
        SliderPage page;
        page.Volume.Max = 10.0f;
        SUBCASE("Upwards") {
            page.Volume.Step = 3.0f;
            for (int i = 0; i < 5; i++)
                page.PressKey(KeyCode::Right);
            CHECK(page.Told == std::vector<float> { 3.0f, 6.0f, 9.0f, 10.0f });
            for (int i = 0; i < 5; i++)
                page.PressKey(KeyCode::Left);
            CHECK(page.Told == std::vector<float> { 3.0f, 6.0f, 9.0f, 10.0f, 9.0f, 6.0f, 3.0f, 0.0f });
        }
        SUBCASE("From between two steps") {
            page.Volume.Step = 3.0f;
            for (KeyCode key : { KeyCode::Left, KeyCode::Right }) {
                page.Volume.Value = 4.0f;
                page.PressKey(key);
            }
            CHECK(page.Told == std::vector<float> { 3.0f, 6.0f });
        }
        SUBCASE("From the larger end to the smaller one") {
            page.Volume.Min = 10.0f;
            page.Volume.Max = 0.0f;
            page.Volume.Step = 4.0f;
            page.Volume.Value = 10.0f;
            for (int i = 0; i < 4; i++)
                page.PressKey(KeyCode::Right);
            CHECK(page.Told == std::vector<float> { 6.0f, 2.0f, 0.0f });
        }
        SUBCASE("How far a key goes without steps") {
            page.Volume.KeyStep = 0.25f;
            page.PressKey(KeyCode::Right);
            CHECK(page.Told == std::vector<float> { 2.5f });
        }
    }

    TEST_CASE("OnRelease comes once, however the key ends") {
        SliderPage page;
        page.HoldKey(KeyCode::Right);
        for (int i = 0; i < 120 && page.Told.size() < 2; i++)
            page.RunFrame();
        REQUIRE(page.Told.size() == 2);
        CHECK(page.Releases == 0);

        SUBCASE("Let go") { page.LetGoOfKey(KeyCode::Right); }
        SUBCASE("Goes on to another widget") {
            page.HoldKey(KeyCode::Down);
            CHECK(page.GetFocused() == "Below");
        }
        SUBCASE("Turned off") {
            page.Volume.IsEnabled = false;
            page.RunFrame();
        }
        SUBCASE("Another screen has the keys") { page.OpenQuestion(); }
        SUBCASE("Its screen closes") {
            page.Window.Close();
            page.RunFrame();
        }
        CHECK(page.Releases == 1);
        page.LetGoOfKey(KeyCode::Right);
        CHECK(page.Releases == 1);
        CHECK(page.Told.size() == 2);
    }

    TEST_CASE("While a key is held a slider shows the player's value, and then the game's") {
        SliderPage page;
        page.Volume.Value = [] { return 0.5f; };
        page.RunFrame();
        page.HoldKey(KeyCode::Right);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.55f));
        page.LetGoOfKey(KeyCode::Right);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.5f));
    }

    TEST_CASE("What the game sets in OnChange counts with keys too") {
        SliderPage page;
        page.Volume.Value = 0.45f;
        page.Volume.OnChange = [&](float value) {
            page.Told.push_back(value);
            page.Volume.Value = std::min(value, 0.5f);
        };
        page.HoldKey(KeyCode::Right);
        page.RunFrame(120);
        CHECK(page.Volume.Value.Get() == 0.5f);
        CHECK(page.Told.size() == 2);

        page.LetGoOfKey(KeyCode::Right);
        page.PressKey(KeyCode::Left);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.45f));
    }

    TEST_CASE("A slider that removes itself or its screen while it changes is told nothing more") {
        SliderPage page;
        int changes = 0;
        std::function<void()> go;
        SUBCASE("Itself") { go = [&] { page.Volume.Remove(); }; }
        SUBCASE("Its screen") { go = [&] { page.Window.Close(); }; }
        page.Volume.OnChange = [&](float) {
            changes++;
            go();
        };
        page.PressKey(KeyCode::Right);
        CHECK(changes == 1);
        CHECK(page.Releases == 0);
    }

    TEST_CASE("When the slider goes that a held key changes, that key does nothing more until it is let go") {
        SliderPage page;
        page.AddButton("Right", 1200.0f, 0.0f);
        page.HoldKey(KeyCode::Right);
        CHECK(page.Told.size() == 1);
        page.Volume.Remove();
        page.RunFrame();
        CHECK(page.GetFocused() == "Below");
        page.RunFrame(60);
        CHECK(page.GetFocused() == "Below");
        page.LetGoOfKey(KeyCode::Right);
        page.PressKey(KeyCode::Right);
        CHECK(page.GetFocused() == "Right");
    }

    TEST_CASE("Accept while an arrow is held presses, and the arrow does nothing more until it is pressed again") {
        PlayedButtons page;
        page.HoldKey(KeyCode::Up);
        CHECK(page.IsHighlighted(page.Middle));
        page.HoldKey(KeyCode::Enter);
        page.RunFrame(60);
        CHECK(page.IsPressedByKey(page.Middle));
        page.LetGoOfKey(KeyCode::Enter);
        page.RunFrame(60);
        CHECK_FALSE(page.IsPressedByKey(page.Middle));
        CHECK(page.IsHighlighted(page.Middle));
        page.LetGoOfKey(KeyCode::Up);
        page.PressKey(KeyCode::Up);
        CHECK(page.IsHighlighted(page.High));
    }

    TEST_CASE("A key that only showed the focus does nothing more until it is pressed again") {
        SliderPage page;
        page.MoveMouse(page.Volume);
        page.MoveMouseAway();
        REQUIRE_FALSE(page.IsHighlighted(page.Volume));

        page.HoldKey(KeyCode::Right);
        page.RunFrame(60);
        CHECK(page.IsHighlighted(page.Volume));
        CHECK(page.Told.empty());
        page.LetGoOfKey(KeyCode::Right);
        page.PressKey(KeyCode::Right);
        CHECK(page.Told.size() == 1);
    }

    TEST_CASE("Left and right change a choice, and stay on it at its ends") {
        PlayedPage page;
        Choice& quality = page.Window.Add<Choice>();
        quality.Options = { "Low", "Medium", "High" };
        page.AddButton("Beside", 900.0f, 450.0f);
        SUBCASE("With arrows") {}
        SUBCASE("As tabs") { quality.AsTabs = true; }
        page.RunFrame(3);

        std::vector<size_t> told;
        quality.OnChange = [&](size_t option) { told.push_back(option); };
        for (KeyCode key : { KeyCode::Left, KeyCode::Right, KeyCode::Right, KeyCode::Right, KeyCode::Left })
            page.PressKey(key);
        CHECK(told == std::vector<size_t> { 1, 2, 1 });
        CHECK(page.GetFocused() == "Choice");
    }

    TEST_CASE("The shoulder buttons turn the pages, wherever the focus is") {
        TabsPage page;
        page.Tabs.AsTabs = true;
        page.RunFrame();
        page.PressKey(KeyCode::Down);
        CHECK(page.GetFocused() == "Second");

        CHECK(page.GoToPage(true) == "Second");
        CHECK(page.Tabs.GetChosen() == 1);
        CHECK(page.GoToPage(false) == "Second");
        CHECK(page.Tabs.GetChosen() == 0);

        page.MoveMouse(page.Window.Get<Button>("First"));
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

    TEST_CASE("The key that led to a slider or a choice changes it only when it is pressed again") {
        PlayedPage page;
        Slider& volume = page.Window.Add<Slider>("Volume");
        Choice& quality = page.Window.Add<Choice>("Quality");
        Dial& dial = page.Window.Add<Dial>();
        dial.Width = dial.Height = 50.0f;
        quality.Options = { "Low", "High" };
        volume.Place = quality.Place = dial.Place = Place::BottomRight;
        page.AddButton("Beside", 0.0f, 0.0f).StartsFocused = true;
        SUBCASE("Slider") { quality.IsShown = dial.IsShown = false; }
        SUBCASE("Choice") { volume.IsShown = dial.IsShown = false; }
        SUBCASE("A widget of the game") { volume.IsShown = quality.IsShown = false; }
        page.RunFrame(3);
        REQUIRE(page.GetFocused() == "Beside");

        page.HoldKey(KeyCode::Right);
        page.RunFrame(60);
        CHECK(page.GetFocused() != "Beside");
        CHECK(volume.Value.Get() == 0.0f);
        CHECK(quality.GetChosen() == 0);
        CHECK(dial.Turns == 0);

        page.LetGoOfKey(KeyCode::Right);
        page.PressKey(KeyCode::Right);
        CHECK(volume.Value.Get() + (float)quality.GetChosen() + (float)dial.Turns > 0.0f);
    }

    TEST_CASE("The mouse takes a slider over from a key, and each of them releases it once") {
        SliderPage page;
        page.HoldKey(KeyCode::Right);
        page.MoveMouse(page.Window.Get<Widget>("SliderBar"));
        page.PressMouse();
        CHECK(page.Releases == 1);
        page.LetGoOfKey(KeyCode::Right);
        page.PressKey(KeyCode::Right);
        CHECK(page.Releases == 1);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.5f));
        page.ReleaseMouse();
        CHECK(page.Releases == 2);
    }

    TEST_CASE("SetNext to the left or right of what these keys change is an error, once") {
        SliderPage page;
        page.Volume.SetNext(Side::Right, "Below");
        page.Volume.SetNext(Side::Bottom, "Below");
        ErrorLog log;
        page.PressKey(KeyCode::Right);
        page.PressKey(KeyCode::Right);
        CHECK(page.Told.size() == 2);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("change a Slider") != std::string::npos);
        page.PressKey(KeyCode::Down);
        CHECK(page.GetFocused() == "Below");
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("Of two choices with tabs the one with the focus turns its pages, and else the first") {
        TabsPage page;
        Choice& more = page.Window.Add<Choice>();
        more.SetName("More");
        more.Options = { "One", "Two" };
        more.Place = Place::BottomRight;
        page.Tabs.AsTabs = more.AsTabs = true;
        page.RunFrame(3);
        page.MoveMouse(more);
        CHECK(page.GoToPage(true) == "More");
        CHECK(more.GetChosen() == 1);
        CHECK(page.Tabs.GetChosen() == 0);

        page.MoveMouse(page.Window.Get<Button>("First"));
        CHECK(page.GoToPage(true) == "First");
        CHECK(more.GetChosen() == 1);
        CHECK(page.Tabs.GetChosen() == 1);
    }
}
