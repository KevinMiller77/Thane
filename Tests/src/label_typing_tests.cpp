#include <doctest/doctest.h>

#include <utility>
#include <string>

#include <Thane.h>

#include "drawn_picture.h"
#include "text_project.h"

using namespace Thane;

namespace {
    struct TypedLine {
        explicit TypedLine(const Live<Text>& text) : Line(Window.Add<Label>(text)) {
            Line.Typewriter = { .LettersPerSecond = 10.0f };
            Line.OnLetter = [this](char32_t letter) { Told += letter; };
            Line.OnTyped = [this] { Ends++; };
            RunFrame(0.0f);
        }

        void RunFrame(float seconds) {
            Window.Update(seconds);
            Window.LayOut({ 1000.0f, 500.0f });
        }

        void Run(float seconds) {
            for (int i = 0; i < (int)(seconds * 100.0f + 0.5f); i++)
                RunFrame(0.01f);
        }

        std::u32string Take() { return std::exchange(Told, {}); }

        Screen Window;
        Label& Line;
        std::u32string Told;
        int Ends = 0;
    };
}

TEST_SUITE("Letters of a label") {
    TEST_CASE("They come one by one, and once all are there it says so once") {
        TypedLine page("Go on");
        CHECK(page.Line.IsTyping());
        CHECK(page.Told.empty());
        page.Run(0.25f);
        CHECK(page.Take() == U"Go");
        CHECK(page.Ends == 0);
        page.Run(0.3f);
        CHECK(page.Take() == U" on");
        CHECK(page.Ends == 1);
        CHECK_FALSE(page.Line.IsTyping());
        page.Run(1.0f);
        CHECK(page.Told.empty());
        CHECK(page.Ends == 1);
    }

    TEST_CASE("It is as big as the whole text from the start") {
        TypedLine page("Go on");
        const Vec2f size = page.Line.GetBox().GetSize();
        CHECK(size.X > 0.0f);
        page.Run(1.0f);
        CHECK(page.Line.GetBox().GetSize() == size);
    }

    TEST_CASE("A long frame tells every letter, in order") {
        TypedLine page("Go on");
        page.RunFrame(10.0f);
        CHECK(page.Told == U"Go on");
        CHECK(page.Ends == 1);
    }

    TEST_CASE("Tags pause and change the speed, also at the end") {
        TypedLine page("");
        page.Line.RichText = true;
        page.Line.Text = "a[wait=0.5]b[speed=0.5]c[/speed]d[wait=1]";
        page.Run(0.12f);
        CHECK(page.Take() == U"a");
        page.Run(0.5f);
        CHECK(page.Take().empty());
        page.Run(0.1f);
        CHECK(page.Take() == U"b");
        page.Run(0.1f);
        CHECK(page.Take().empty());
        page.Run(0.2f);
        CHECK(page.Take() == U"cd");
        CHECK(page.Ends == 0);
        CHECK(page.Line.IsTyping());
        page.Run(1.1f);
        CHECK(page.Ends == 1);
    }

    TEST_CASE("ShowAll shows the rest without telling its letters, and OnTyped comes with the next frame") {
        TypedLine page("Go on");
        page.Run(0.15f);
        page.Take();
        page.Line.ShowAll();
        CHECK_FALSE(page.Line.IsTyping());
        CHECK(page.Ends == 0);
        page.Line.ShowAll();
        page.Run(1.0f);
        CHECK(page.Told.empty());
        CHECK(page.Ends == 1);
        page.Line.ShowAll();
        page.Run(0.1f);
        CHECK(page.Ends == 1);
    }

    TEST_CASE("Another text starts from the beginning, also in the middle of one") {
        TypedLine page("Go on");
        page.Run(0.25f);
        SUBCASE("While it types") {}
        SUBCASE("After it was shown") { page.Line.ShowAll(); }
        page.Take();
        page.Line.Text = "Stop";
        CHECK(page.Line.IsTyping());
        page.Run(0.15f);
        CHECK(page.Take() == U"S");
        CHECK(page.Ends == 0);
        page.Run(1.0f);
        CHECK(page.Take() == U"top");
        CHECK(page.Ends == 1);
    }

    TEST_CASE("While only numbers in it change, it goes on from where it is") {
        int laps = 1;
        TypedLine page([&] { return Text("{Laps} laps", { { "Laps", laps } }); });
        for (; laps < 60; laps++)
            page.RunFrame(0.01f);
        page.Run(0.2f);
        CHECK(page.Told.size() == 7);
        CHECK(page.Ends == 1);
        laps = 1000;
        page.Run(0.1f);
        CHECK_FALSE(page.Line.IsTyping());
        CHECK(page.Ends == 1);
    }

    TEST_CASE("A line that is said again is typed again, also with another number, and says so again") {
        TextProject project("    Left: { en: \"{Laps} laps\" }\n");
        TypedLine page(TextID("Left", { { "Laps", 2 } }));
        int ends = 2;
        std::u32string words = U"2 laps";
        SUBCASE("The same") { page.Run(1.0f); }
        SUBCASE("Another number") {
            page.Run(1.0f);
            page.Line.Text = TextID("Left", { { "Laps", 3 } });
            words = U"3 laps";
        }
        SUBCASE("In the middle of it") {
            page.Run(0.25f);
            ends = 1;
        }
        page.Take();
        page.Line.TypeAgain();
        CHECK(page.Line.IsTyping());
        page.Run(1.0f);
        CHECK(page.Told == words);
        CHECK(page.Ends == ends);
    }

    TEST_CASE("In a pause of its owner it waits, unless its screen has the time of the app") {
        for (bool usesAppTime : { false, true }) {
            ScreenList screens;
            Screen& screen = screens.Add("Talk");
            screen.UsesAppTime = usesAppTime;
            Label& line = screen.Add<Label>("Go on");
            line.Typewriter = { .LettersPerSecond = 10.0f };
            int letters = 0;
            line.OnLetter = [&](char32_t) { letters++; };

            const auto run = [&](bool standsStill) {
                for (int i = 0; i < 26; i++) {
                    screens.LayOut({ 1000.0f, 500.0f });
                    screens.Update(0.01f, 0.01f, standsStill);
                }
                return letters;
            };
            CHECK(run(true) == (usesAppTime ? 2 : 0));
            CHECK(run(false) == (usesAppTime ? 5 : 2));
        }
    }

    TEST_CASE("It goes on also when the number takes another form of the text, with other words") {
        TextProject project("    Left: { en: { One: Last lap, Other: \"{Laps} laps\" } }\n");
        int laps = 2;
        TypedLine page([&] { return TextID("Left", { { "Laps", laps } }); });
        page.Run(0.35f);
        CHECK(page.Take() == U"2 l");
        laps = 1;
        page.Run(1.0f);
        CHECK(page.Told == U"t lap");
        CHECK(page.Ends == 1);
        laps = 2;
        page.Run(0.1f);
        CHECK_FALSE(page.Line.IsTyping());
    }

    TEST_CASE("In another language all of it is shown, because the player was reading it") {
        TextProject project("    Hello: { en: Good morning, de: Guten Morgen }\n");
        TypedLine page(TextID("Hello"));
        page.Run(0.35f);
        CHECK(page.Take() == U"Goo");
        Languages::Set("de");
        CHECK_FALSE(page.Line.IsTyping());
        page.Run(0.1f);
        CHECK(page.Told.empty());
        CHECK(page.Ends == 1);
        Languages::Set("en");
        page.Run(1.0f);
        CHECK(page.Told.empty());
        CHECK(page.Ends == 1);
    }

    TEST_CASE("A hidden label waits, without a speed only the end is told, and without a text nothing") {
        TypedLine page("Go on");
        SUBCASE("Hidden") {
            page.Line.IsShown = false;
            page.Run(1.0f);
            CHECK(page.Told.empty());
            page.Line.IsShown = true;
            page.Run(1.0f);
            CHECK(page.Told == U"Go on");
        }
        SUBCASE("No text") {
            page.Line.Text = "";
            page.Run(1.0f);
            CHECK_FALSE(page.Line.IsTyping());
            CHECK(page.Ends == 0);
        }
        SUBCASE("The speed is taken away") {
            page.Line.Typewriter = {};
            page.Run(1.0f);
            CHECK_FALSE(page.Line.IsTyping());
            CHECK(page.Told.empty());
            CHECK(page.Ends == 1);
            page.Line.Text = "Stop";
            page.Run(1.0f);
            CHECK(page.Told.empty());
            CHECK(page.Ends == 2);
            page.Line.TypeAgain();
            page.Run(1.0f);
            CHECK(page.Ends == 3);
        }
    }

    TEST_CASE("What is told may change the text, remove the label or close the screen") {
        TypedLine page("Go on");
        SUBCASE("The next line") {
            page.Line.OnTyped = [&] {
                if (page.Ends++ == 0)
                    page.Line.Text = "Stop";
            };
            page.Run(2.0f);
            CHECK(page.Told == U"Go onStop");
            CHECK(page.Ends == 2);
        }
        SUBCASE("ShowAll") {
            page.Line.OnLetter = [&](char32_t letter) {
                page.Told += letter;
                page.Line.ShowAll();
            };
            page.Line.OnTyped = [&] {
                page.Ends++;
                page.Line.ShowAll();
            };
            page.RunFrame(10.0f);
            page.Run(1.0f);
            CHECK(page.Told == U"G");
            CHECK(page.Ends == 1);
        }
        SUBCASE("Another text in the middle") {
            page.Line.OnLetter = [&](char32_t letter) {
                page.Told += letter;
                if (page.Told == U"Go")
                    page.Line.Text = "ne";
            };
            page.RunFrame(10.0f);
            page.Run(1.0f);
            CHECK(page.Told == U"Gone");
        }
        SUBCASE("Remove") {
            page.Line.OnLetter = [&](char32_t letter) {
                page.Told += letter;
                page.Line.Remove();
            };
            page.RunFrame(10.0f);
            CHECK(page.Told == U"G");
            CHECK(page.Ends == 0);
        }
        SUBCASE("Close") {
            page.Line.OnTyped = [&] { page.Window.Close(); };
            page.RunFrame(10.0f);
            CHECK_FALSE(page.Window.IsOpen());
        }
    }

    TEST_CASE("A label of the game with an OnUpdate of its own types too") {
        struct OwnLabel : Label {
            using Label::Label;
            void OnUpdate(float seconds) override {}
        };
        Screen screen;
        OwnLabel& label = screen.Add<OwnLabel>("Go");
        label.Typewriter = { .LettersPerSecond = 10.0f };
        int letters = 0;
        label.OnLetter = [&](char32_t) { letters++; };
        for (int i = 0; i < 30; i++) {
            screen.Update(0.01f);
            screen.LayOut({ 1000.0f, 500.0f });
        }
        CHECK(letters == 2);
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, the letters that aren't there yet aren't drawn, also not in the first frame of a new text") {
        if (!DrawnPicture::CanDraw())
            return;

        const auto countBright = [](float seconds, bool isNew) {
            DrawnPicture picture(80, 20, [&] {
                Screen screen;
                Label& label = screen.Add<Label>("WWWW");
                label.Size = 16.0f;
                label.Typewriter = { .LettersPerSecond = 10.0f };
                screen.Update(0.0f);
                screen.LayOut({ 80.0f, 20.0f });
                screen.Update(seconds);
                if (isNew)
                    label.Text = "WWW";
                screen.LayOut({ 80.0f, 20.0f });
                screen.Draw(1.0f);
            });
            int bright = 0;
            for (int x = 0; x < 80; x++) {
                for (int y = 0; y < 20; y++)
                    bright += picture.GetColor(x, y).X > 0.5f;
            }
            return bright;
        };
        const int two = countBright(0.25f, false), all = countBright(1.0f, false);
        CHECK(countBright(0.0f, false) == 0);
        CHECK(two > 0);
        CHECK(two < all);
        CHECK(countBright(1.0f, true) == 0);
    }
#endif
}
