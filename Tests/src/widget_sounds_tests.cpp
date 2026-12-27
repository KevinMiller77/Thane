#include <doctest/doctest.h>

#include <Thane.h>
#include <UI/UISounds.h>

#include "app_frame.h"
#include "clicked_page.h"
#include "silence.h"

using namespace Thane;

namespace {
    using Sounds = std::vector<Ref<Sound>>;

    struct PageWithSounds : ClickedPage {
        PageWithSounds() {
            Window.Style = Styles;
            Start.IsEnabled = [this] { return IsOn; };
            UISounds::Stop();
        }

        ~PageWithSounds() { UISounds::Stop(); }

        Sounds TakePlaying() {
            const Sounds playing = UISounds::GetPlaying();
            UISounds::Stop();
            return playing;
        }

        Speakers Loud;
        TempFolder Folder;
        Ref<Sound> Focus = MakeSilence(Folder);
        Ref<Sound> Click = MakeSilence(Folder);
        Ref<Sound> Off = MakeSilence(Folder);
        Ref<UIStyle> Styles = CreateRef<UIStyle>();
        Button& Start = Window.Add<Button>("Start");
        bool IsOn = true;
    };

    class Menu : public AppState {
    public:
        using AppState::AddScreen;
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
