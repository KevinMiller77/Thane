#include <doctest/doctest.h>

#include <string>

#include <Thane.h>

#include "played_page.h"

using namespace Thane;

namespace {
    struct PlayedAnswers : PlayedPage {
        PlayedAnswers() {
            Answers.Width = Answers.Height = Size::Fill();
            Show("Old");
            RunFrame(2);
            PressKey(KeyCode::Down);
            PressKey(KeyCode::Down);
        }

        void Show(const std::string& name, const std::string& startsFocused = "") {
            for (int i = 1; i <= 3; i++) {
                Button& answer = AddButton(name + " " + std::to_string(i), 0.0f, 300.0f - i * 100.0f, &Answers);
                answer.StartsFocused = answer.GetName() == startsFocused;
            }
        }

        Panel& Answers = Window.Add<Panel>();
        Button& Skip = AddButton("Skip", 150.0f, 100.0f);
    };

    struct PlayedRows : PlayedPage {
        explicit PlayedRows(bool hasSkip) {
            Answers.Width = Answers.Height = Size::Fill();
            for (int i = 0; i < 3; i++) {
                Rows[i] = &Answers.Add<Panel>();
                Rows[i]->Width = Rows[i]->Height = Size::Fill();
                AddButton("Answer " + std::to_string(i + 1), 0.0f, 200.0f - i * 100.0f, Rows[i]);
            }
            if (hasSkip)
                AddButton("Skip", 150.0f, 0.0f);

            RunFrame(2);
            PressKey(KeyCode::Down);
            PressKey(KeyCode::Down);
        }

        void ShowRows(int count) {
            for (int i = 0; i < 3; i++)
                Rows[i]->IsShown = i < count;
        }

        Panel& Answers = Window.Add<Panel>();
        Panel* Rows[3] = {};
    };

    struct PlayedSaves : PlayedPage {
        PlayedSaves() {
            Saves.Width = 300.0f;
            Saves.Height = 400.0f;
            Saves.Count = [this] { return Names.size(); };
            Saves.ShowItem = [this](Row& row, size_t index) {
                row.SetName(Names[index]);
                row.Height = 50.0f;
            };
            RunFrame(2);
        }

        std::vector<std::string> Names = { "A", "B", "C" };
        List& Saves = Window.Add<List>();
    };
}

TEST_SUITE("Focus in a group") {
    TEST_CASE("When all are replaced, the first has it, or the one that says so") {
        std::string startsFocused, expected = "New 1", next = "New 2";
        SUBCASE("The first") {}
        SUBCASE("The one that says so") {
            startsFocused = expected = "New 2";
            next = "New 3";
        }

        for (int framesBetween : { 0, 5 }) {
            CAPTURE(framesBetween);
            PlayedAnswers page;
            REQUIRE(page.GetFocused() == "Old 3");

            page.Answers.Clear();
            if (framesBetween > 0) {
                page.RunFrame(framesBetween);
                CHECK(page.GetFocused() == "Skip");
            }

            page.Show("New", startsFocused);
            page.RunFrame(2);
            CHECK(page.GetFocused() == expected);
            CHECK(page.IsHighlighted(page.Window.Get<Button>(expected)));

            page.PressKey(KeyCode::Down);
            CHECK(page.GetFocused() == next);
        }
    }

    TEST_CASE("Hidden ones that come back are new, and can come in slowly") {
        PlayedAnswers page;
        page.Answers.IsShown = false;
        page.RunFrame(3);
        CHECK(page.GetFocused() == "Skip");

        page.Answers.IsShown = true;
        page.Answers.Opacity = 0.0f;
        page.RunFrame(3);
        CHECK(page.GetFocused() == "Skip");
        page.Answers.Opacity = 0.1f;
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Old 1");
    }

    TEST_CASE("Answers in rows of their own that are hidden and used again are new too") {
        for (bool hasSkip : { false, true }) {
            for (int count : { 3, 2 }) {
                for (bool saysSo : { false, true }) {
                    CAPTURE(hasSkip);
                    CAPTURE(count);
                    CAPTURE(saysSo);
                    PlayedRows page(hasSkip);
                    REQUIRE(page.GetFocused() == "Answer 3");

                    page.Window.Get<Button>("Answer 2").StartsFocused = saysSo;
                    for (int time = 0; time < 2; time++) {
                        page.ShowRows(0);
                        page.RunFrame(3);
                        CHECK(page.GetFocused() == (hasSkip ? "Skip" : ""));

                        page.ShowRows(count);
                        page.RunFrame(2);
                        CHECK(page.GetFocused() == (saysSo ? "Answer 2" : "Answer 1"));
                    }
                }
            }
        }
    }

    TEST_CASE("One row that is hidden leaves the focus to the nearest") {
        PlayedRows page(true);
        page.ShowRows(2);
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Answer 2");

        page.ShowRows(0);
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Skip");
        page.ShowRows(3);
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Answer 1");
    }

    TEST_CASE("Answers that are off first, and only then replaced, are replaced all the same") {
        PlayedAnswers page;
        page.Answers.IsEnabled = false;
        page.RunFrame(3);
        REQUIRE(page.GetFocused() == "Skip");

        page.Answers.Clear();
        page.Answers.IsEnabled = true;
        page.Show("New");
        page.RunFrame(2);
        CHECK(page.GetFocused() == "New 1");
    }

    TEST_CASE("Who has chosen another one meanwhile keeps it") {
        PlayedAnswers page;
        Button& more = page.AddButton("More", 300.0f, 100.0f);
        page.Answers.Clear();
        page.RunFrame(3);
        REQUIRE(page.GetFocused() == "Skip");
        SUBCASE("By keys") { page.PressKey(KeyCode::Right); }
        SUBCASE("By mouse") { page.MoveMouse(more); }
        CHECK(page.GetFocused() == "More");

        page.Show("New");
        page.RunFrame(3);
        CHECK(page.GetFocused() == "More");
    }

    TEST_CASE("After the mouse, keys start at the first of the new ones") {
        PlayedAnswers page;
        page.MoveMouse(page.Window.Get<Button>("Old 2"));
        CHECK(page.GetFocused() == "Old 2");
        page.MoveMouseAway();
        page.Answers.Clear();
        page.Show("New");
        page.RunFrame(2);
        CHECK_FALSE(page.IsHighlighted(page.Window.Get<Button>("New 1")));

        page.PressKey(KeyCode::Down);
        CHECK(page.IsHighlighted(page.Window.Get<Button>("New 1")));
    }

    TEST_CASE("If some of the old ones are still there, the nearest has it") {
        PlayedAnswers page;
        SUBCASE("One was removed") {
            page.Window.Get<Button>("Old 3").Remove();
            page.RunFrame(2);
            CHECK(page.GetFocused() == "Old 2");
        }
        SUBCASE("One is off for a while") {
            page.Window.Get<Button>("Old 3").IsEnabled = false;
            page.RunFrame(2);
            CHECK(page.GetFocused() == "Old 2");
        }
        SUBCASE("All are off for a while") {
            page.Answers.IsEnabled = false;
            page.RunFrame(2);
            CHECK(page.GetFocused() == "Skip");
            page.Answers.IsEnabled = true;
            page.RunFrame(2);
            CHECK(page.GetFocused() == "Skip");
        }
    }

    TEST_CASE("In a list, the nearest item has it when one goes, and the first when all are others") {
        PlayedSaves page;
        page.PressKey(KeyCode::Down);
        page.PressKey(KeyCode::Down);
        REQUIRE(page.GetFocused() == "C");
        SUBCASE("The last one goes") {
            page.Names.pop_back();
            page.RunFrame(3);
            CHECK(page.GetFocused() == "B");
        }
        SUBCASE("All go, and others come later") {
            page.Names.clear();
            page.RunFrame(3);
            CHECK(page.GetFocused() == "");
            page.Names = { "X", "Y", "Z" };
            page.RunFrame(3);
            CHECK(page.GetFocused() == "X");
        }
    }

    TEST_CASE("A screen that was hidden still knows its place") {
        PlayedAnswers page;
        page.Window.IsShown = false;
        page.RunFrame(3);
        page.Window.IsShown = true;
        page.RunFrame(3);
        CHECK(page.GetFocused() == "Old 3");
    }
}
