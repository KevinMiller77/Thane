#include <doctest/doctest.h>

#include <Thane.h>
#include <UI/UISounds.h>

#include "app_frame.h"
#include "clicked_page.h"
#include "played_page.h"
#include "silence.h"

using namespace Thane;

namespace {
    using Sounds = std::vector<Ref<Sound>>;

    struct SoundsOfLooks {
        SoundsOfLooks() { UISounds::Stop(); }
        ~SoundsOfLooks() { UISounds::Stop(); }

        Sounds TakePlaying() {
            Sounds playing;
            for (const Ref<SoundPlayer>& player : UISounds::GetPlaying())
                playing.push_back(player->GetSound().Get());
            UISounds::Stop();
            return playing;
        }

        Speakers Loud;
        TempFolder Folder;
        Ref<Sound> Focus = MakeSilence(Folder);
        Ref<Sound> Click = MakeSilence(Folder);
        Ref<Sound> Off = MakeSilence(Folder);
        Ref<UIStyle> Styles = CreateRef<UIStyle>();
    };

    struct PageWithSounds : ClickedPage, SoundsOfLooks {
        using SoundsOfLooks::Click;

        PageWithSounds() {
            Window.Style = Styles;
            Start.IsEnabled = [this] { return IsOn; };
        }

        Button& Start = Window.Add<Button>("Start");
        bool IsOn = true;
    };

    struct PlayedSounds : PlayedPage, SoundsOfLooks {
        PlayedSounds() { Window.Style = Styles; }
    };

    class Menu : public AppState {
    public:
        using AppState::AddScreen;
    };

    class Dial : public Widget {
    public:
        bool GoesOnTurn = false;

    protected:
        bool CanFocus() const override { return true; }

        bool OnMove(Side side) override {
            if (GoesOnTurn)
                Remove();
            PlaySoundOf(&Look::Pressed);

            return true;
        }
    };
}

TEST_SUITE("Sounds of widgets") {
    TEST_CASE("One for the focus, one for a press and one for a press on what is off") {
        PageWithSounds page;
        Look look;
        look.Focused.Sound = page.Focus;
        look.Pressed.Sound = page.Click;
        look.Disabled.Sound = page.Off;
        page.Styles->SetLook("Button", look);
        page.RunFrame();
        CHECK(page.TakePlaying().empty());

        page.MoveMouse(page.Start);
        page.RunFrame();
        page.PointAt(page.Start);
        CHECK(page.TakePlaying() == Sounds{ page.Focus });

        page.Press();
        CHECK(page.TakePlaying() == Sounds{ page.Click });
        page.Release();
        page.RunFrame();
        CHECK(page.TakePlaying().empty());

        page.IsOn = false;
        page.RunFrame();
        page.PointAt(page.Start);
        CHECK(page.TakePlaying().empty());
        page.Press();
        CHECK(page.TakePlaying() == Sounds{ page.Off });
    }

    TEST_CASE("The focus is only heard when the mouse has gone there, and a new one ends the last") {
        PageWithSounds page;
        Look look;
        look.Focused.Sound = page.Focus;
        page.Styles->SetLook("Button", look);
        Button& other = page.Window.Add<Button>("Other");
        other.Place = Place::Center;
        page.RunFrame();
        page.PointAt(page.Start);
        CHECK(page.TakePlaying().empty());

        page.IsOn = false;
        page.RunFrame();
        page.PointAt(page.Start);
        page.IsOn = true;
        page.RunFrame();
        page.PointAt(page.Start);
        CHECK(page.TakePlaying().empty());

        page.MoveMouse(other);
        page.MoveMouse(page.Start);
        page.MoveMouse(other);
        CHECK(page.TakePlaying() == Sounds{ page.Focus });
    }

    TEST_CASE("A mouse that moves in the window is one that has moved") {
        PageWithSounds sounds;
        Look look;
        look.Focused.Sound = sounds.Focus;
        sounds.Styles->SetLook("Button", look);
        const Ref<Menu> menu = CreateRef<Menu>();
        AppStates::Push(menu);
        AppStates::ApplyChanges();
        Screen& screen = menu->AddScreen();
        screen.Style = sounds.Styles;
        Button& start = screen.Add<Button>("Start");
        start.Place = Place::TopLeft;
        RunAppFrame(0.25f, 0.25f, 5, [](float) {});
        CHECK(sounds.TakePlaying().empty());

        MouseMovedEvent moved(Vec2f(5.0f, 5.0f));
        AppStates::OnEvent(moved);
        RunAppFrame(0.25f, 0.25f, 5, [](float) {});
        CHECK(sounds.TakePlaying() == Sounds{ sounds.Focus });
        RunAppFrame(0.25f, 0.25f, 5, [](float) {});
        CHECK(sounds.TakePlaying().empty());
        AppStates::Shutdown();
    }

    TEST_CASE("A choice is lit up and heard as one, whichever of its parts the mouse goes to") {
        PageWithSounds page;
        Look look;
        look.Focused.Sound = page.Focus;
        page.Styles->SetLook("Choice", look);
        page.Styles->SetLook("Button", look);
        Choice& quality = page.Window.Add<Choice>("Quality");
        quality.Options = { "Low", "High" };
        quality.Place = Place::Center;
        page.RunFrame();
        page.MoveMouse(quality.GetBox().Min + Vec2f(5.0f, 5.0f));
        CHECK(page.TakePlaying() == Sounds{ page.Focus });

        const Button& arrow = page.Window.Get<Button>("ChoiceArrow1");
        page.MoveMouse(arrow);
        CHECK(page.Window.GetFocus().IsHighlighted(quality));
        CHECK(page.Window.GetFocus().IsHighlighted(arrow));
        page.MoveMouse(quality.GetBox().Min + Vec2f(5.0f, 5.0f));
        CHECK(page.TakePlaying().empty());
        CHECK_FALSE(page.Window.GetFocus().IsHighlighted(arrow));
    }

    TEST_CASE("A choice changed by a key sounds like a press on its arrow or tab, and is quiet at its ends") {
        PlayedSounds page;
        Look arrow, tab;
        arrow.Pressed.Sound = page.Click;
        tab.Pressed.Sound = page.Off;
        page.Styles->SetLook("ChoiceArrow", arrow);
        page.Styles->SetLook("ChoiceTab", tab);

        Choice& quality = page.Window.Add<Choice>("Quality");
        quality.Options = { "Low", "High" };
        quality.Value = 1;
        Ref<Sound> expected = page.Click;
        SUBCASE("With arrows") {}
        SUBCASE("As tabs") {
            quality.AsTabs = true;
            expected = page.Off;
        }

        page.RunFrame(3);
        page.TakePlaying();
        for (KeyCode key : { KeyCode::Left, KeyCode::Right }) {
            page.PressKey(key);
            CHECK(quality.GetChosen() == (key == KeyCode::Right ? 1 : 0));
            CHECK(page.TakePlaying() == Sounds{ expected });
            page.PressKey(key);
            CHECK(page.TakePlaying().empty());
        }
    }

    TEST_CASE("A widget of a game plays the sound of its look too, and nothing once it is gone") {
        PlayedSounds page;
        Look look;
        look.Pressed.Sound = page.Click;
        page.Styles->SetLook("Dial", look);
        Dial& dial = page.Window.Add<Dial>();
        dial.SetName("Dial");
        page.RunFrame(2);
        page.PressKey(KeyCode::Right);
        CHECK(page.TakePlaying() == Sounds{ page.Click });

        dial.GoesOnTurn = true;
        page.PressKey(KeyCode::Right);
        CHECK(page.GetFocused() == "");
        CHECK(page.TakePlaying().empty());
    }

    TEST_CASE("The look in Style comes first, and what it doesn't say is that of the type") {
        PageWithSounds page;
        Look usual, danger;
        usual.Focused.Sound = page.Focus;
        usual.Pressed.Sound = page.Click;
        danger.Pressed.Sound = page.Off;
        page.Styles->SetLook("Button", usual);
        page.Styles->SetLook("Button.Danger", danger);
        page.Start.Style = "Button.Danger";
        page.RunFrame();
        page.MoveMouse(page.Start);
        CHECK(page.TakePlaying() == Sounds{ page.Focus });
        page.Press();
        CHECK(page.TakePlaying() == Sounds{ page.Off });
    }

    TEST_CASE("The usual one counts for each, and without any it is quiet") {
        PageWithSounds page;
        page.RunFrame();
        page.PointAt(page.Start);
        page.Press();
        page.Release();
        page.PointAt(Vec2f(900.0f, 10.0f));
        CHECK(page.TakePlaying().empty());

        Look look;
        look.Sound = page.Click;
        page.Styles->SetLook("Button", look);
        page.RunFrame();
        page.MoveMouse(page.Start);
        CHECK(page.TakePlaying() == Sounds{ page.Click });
        page.Press();
        CHECK(page.TakePlaying() == Sounds{ page.Click });
    }

    TEST_CASE("SoundVolume counts for all of them, also for one that is playing") {
        PageWithSounds page;
        Look look;
        look.Pressed.Sound = page.Click;
        page.Styles->SetLook("Button", look);
        page.RunFrame();

        UISettings settings;
        settings.SoundVolume = 0.5f;
        REQUIRE(UISettings::Use(settings));
        page.PointAt(page.Start);
        page.Press();
        REQUIRE(UISounds::GetPlaying().size() == 1);
        CHECK(UISounds::GetPlaying()[0]->GetGain() == 0.5f);

        settings.SoundVolume = 0.0f;
        REQUIRE(UISettings::Use(settings));
        CHECK(UISounds::GetPlaying()[0]->GetGain() == 0.0f);
        UISettings::Use({});
    }

    TEST_CASE("It plays on after its click has closed the screen") {
        PageWithSounds page;
        Look look;
        look.Pressed.Sound = page.Click;
        page.Styles->SetLook("Button", look);
        page.Start.OnClick = [&] { page.Window.Close(); };
        page.RunFrame();
        page.ClickedPage::Click(page.Start);
        CHECK_FALSE(page.Window.IsOpen());
        CHECK(page.TakePlaying() == Sounds{ page.Click });
    }
}
