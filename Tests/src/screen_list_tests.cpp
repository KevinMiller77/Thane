#include <doctest/doctest.h>

#include <string>
#include <type_traits>
#include <vector>

#include <Thane.h>
#include <UI/ScreenList.h>

#include "clock_widget.h"

using namespace Thane;

namespace {
    using Names = std::vector<std::string>;

    constexpr float s_Slow = 0.25f;
    constexpr float s_Usual = 0.5f;

    struct Owner {
        void RunFrame() {
            Screens.Update(s_Slow, s_Usual, StandsStill);
            Screens.LayOut({ 1920.0f, 1080.0f });
        }

        Names GetNames() const {
            Names names;
            for (const Ref<Screen>& screen : Screens.GetFromBack())
                names.push_back(screen->GetName());

            return names;
        }

        ScreenList Screens;
        bool StandsStill = false;
    };
}

TEST_SUITE("Screens of an owner") {
    TEST_CASE("They have names of their own, and lie in the order of their Layer, then in which they were added") {
        Owner owner;
        owner.Screens.Add("Tips").Layer = 1;
        owner.Screens.Add("");
        Screen& second = owner.Screens.Add("");
        owner.Screens.Add("Tips");
        owner.Screens.Add("Back").Layer = -1;
        CHECK(owner.GetNames() == Names { "Back", "Screen", "Screen1", "Tips1", "Tips" });

        second.Close();
        CHECK(owner.Screens.Add("").GetName() == "Screen1");
    }

    TEST_CASE("While its owner stands still, so does a screen, unless it uses the time of the app") {
        Owner owner;
        int answer = 1;
        Clock& stopped = owner.Screens.Add("").Add<Clock>();
        Screen& goesOn = owner.Screens.Add("");
        goesOn.UsesAppTime = true;
        Clock& running = goesOn.Add<Clock>();
        stopped.Asked = running.Asked = [&] { return answer; };
        owner.RunFrame();
        CHECK(stopped.Seconds == s_Slow);
        CHECK(running.Seconds == s_Usual);

        owner.StandsStill = true;
        answer = 2;
        owner.RunFrame();
        CHECK(stopped.Asked.Get() == 1);
        CHECK(stopped.Seconds == s_Slow);
        CHECK(running.Asked.Get() == 2);
        CHECK(running.Seconds == s_Usual * 2.0f);
    }

    TEST_CASE("One that is added while its owner stands still is asked once, and what is removed there is deleted") {
        Owner owner;
        owner.StandsStill = true;

        int asked = 0, deleted = 0;
        Clock& clock = owner.Screens.Add("").Add<Clock>();
        clock.Asked = [&] { return ++asked; };
        clock.Deleted = &deleted;
        owner.RunFrame();
        owner.RunFrame();
        CHECK(asked == 1);
        CHECK(clock.Seconds == 0.0f);

        clock.Remove();
        owner.RunFrame();
        CHECK(deleted == 1);

        Screen& closed = owner.Screens.Add("");
        closed.Add<Clock>().Deleted = &deleted;
        closed.Remove();
        CHECK(owner.GetNames() == Names { "Screen" });
        owner.RunFrame();
        CHECK(deleted == 2);
    }

    TEST_CASE("A widget that is added or first shown while its screen stands still is asked once too") {
        Owner owner;
        int asked = 0, askedHidden = 0;
        Row& row = owner.Screens.Add("").Add<Row>();
        Clock& hidden = row.Add<Clock>();
        hidden.IsShown = false;
        hidden.Asked = [&] { return ++askedHidden; };
        owner.RunFrame();

        owner.StandsStill = true;
        row.Add<Clock>().Asked = [&] { return ++asked; };
        owner.RunFrame();
        owner.RunFrame();
        CHECK(asked == 1);
        CHECK(askedHidden == 0);

        hidden.IsShown = true;
        owner.RunFrame();
        owner.RunFrame();
        CHECK(askedHidden == 1);

        int askedIfShown = 0;
        row.Add<Clock>().IsShown = [&] { return ++askedIfShown > 9; };
        owner.RunFrame();
        owner.RunFrame();
        CHECK(askedIfShown == 1);
    }

    TEST_CASE("A function can clear the list, and the rest of its screen isn't asked") {
        Owner owner;
        int asked = 0, deleted = 0;
        Screen& screen = owner.Screens.Add("");
        Clock& first = screen.Add<Clock>();
        first.Deleted = &deleted;
        first.Asked = [&] {
            owner.Screens.Clear();
            return 1;
        };
        screen.Add<Clock>().Asked = [&] { return ++asked; };

        SUBCASE("In an update") {}
        SUBCASE("In the layout") { owner.StandsStill = true; }
        owner.RunFrame();
        CHECK(asked == 0);
        CHECK(deleted == 1);
        CHECK(owner.GetNames().empty());
    }

    TEST_CASE("It can't be copied, or two owners would share their screens") {
        CHECK_FALSE(std::is_copy_constructible_v<ScreenList>);
        CHECK_FALSE(std::is_copy_assignable_v<ScreenList>);
    }

    TEST_CASE("Also while its owner stands still, a screen follows the window") {
        Owner owner;
        owner.StandsStill = true;
        const Screen& screen = owner.Screens.Add("");
        owner.RunFrame();
        CHECK(screen.GetBox().Max == Vec2f(1920.0f, 1080.0f));

        owner.Screens.LayOut({ 1080.0f, 1080.0f });
        CHECK(screen.GetBox().Max == Vec2f(1080.0f, 1080.0f));

        owner.Screens.LayOut({ 3840.0f, 2160.0f });
        CHECK(screen.GetBox().Max == Vec2f(1920.0f, 1080.0f));
    }

    TEST_CASE("Close counts at once, also from a function on the screen, and the rest of it isn't asked") {
        Owner owner;
        Screen& screen = owner.Screens.Add("");
        int asked = 0, deleted = 0;
        Clock& first = screen.Add<Clock>();
        first.Deleted = &deleted;
        first.Asked = [&] {
            screen.Close();
            owner.Screens.Add("Next").Add<Clock>().Asked = [&] { return asked += 10; };
            return 1;
        };
        screen.Add<Clock>().Asked = [&] { return ++asked; };

        owner.RunFrame();
        CHECK(asked == 10);
        CHECK(deleted == 0);
        CHECK(owner.GetNames() == Names { "Next" });

        owner.RunFrame();
        CHECK(deleted == 1);
    }

    TEST_CASE("One that is closed before it was ever seen is asked nothing") {
        Owner owner;
        int asked = 0;
        Screen& screen = owner.Screens.Add("");
        screen.IsShown = [&] { return ++asked > 0; };

        SUBCASE("Before the frame") { screen.Close(); }
        SUBCASE("By one that is asked before it") {
            Screen& first = owner.Screens.Add("");
            first.Add<Clock>().Asked = [&] {
                screen.Close();
                return 1;
            };
            first.UsesAppTime = true;
            owner.StandsStill = true;
        }

        owner.RunFrame();
        CHECK(asked == 0);
    }
}
