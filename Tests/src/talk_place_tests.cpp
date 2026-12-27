#include <doctest/doctest.h>

#include <map>
#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueReader.h>
#include <Dialogue/RunningTalk.h>
#include <Storage/FieldsYAML.h>
#include <Utils/FileIO.h>

#include "talk_box.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Smith );

    using Parts = std::map<std::string, std::string>;

    struct Memory {
        TalkPlace Place;
    };

    TalkPlace SaveAndLoad(const TalkPlace& place) {
        Memory loaded;
        LoadValue(YAML::Load(YAML::Dump(SaveValue(Memory { place }))), loaded);
        return loaded.Place;
    }

    struct Game {
        TalkBox Box;
        bool IsOpen = true;
        TalkPlace Kept;

        Listener OnSent = Events::Listen<DialogueSent>([this](const DialogueSent& sent) {
            if (sent.Is("Keep"))
                Kept = SaveAndLoad(sent.Talk.GetPlace());
            Box.Heard += sent.Is("Keep") ? "keep " : sent.Is("Bell") ? "bell " : "";
        });

        Game() {
            Dialogues::AddQuestion("IsOpen", [this](const Talk&) { return IsOpen; });
        }

        ~Game() {
            Dialogues::Shutdown();
            Storage::Shutdown();
        }

        static Talk Start(const Parts& parts, const TalkPlace& place = {}) {
            const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
            dialogue->SetCodeName(Str::Smith);
            for (const auto& [name, steps] : parts)
                dialogue->AddPart(name) = DialogueSteps(ReadSteps(YAML::Load(steps)));

            return Dialogues::Start(dialogue, {}, { .At = place });
        }

        std::string RunFrame() {
            Box.Heard.clear();
            RunTalkFrame();
            return Box.Heard;
        }

        // Goes on after each line, and picks the first answer
        std::string RunOn(const Talk& talk) {
            Box.Heard.clear();
            do RunTalkFrame();
            while (talk.NextLine() || talk.Pick(0));

            return Box.Heard;
        }

        // At its last line it is kept, saved and loaded, and goes on in the other parts
        std::string KeepAndRunOn(const Parts& parts, int lines, const Parts& changed) {
            const Talk talk = Start(parts);
            RunFrame();
            for (int i = 1; i < lines; i++) {
                CHECK((talk.NextLine() || talk.Pick(0)));
                RunFrame();
            }

            const TalkPlace place = SaveAndLoad(talk.GetPlace());
            talk.Stop();
            return RunOn(Start(changed, place));
        }

        std::string KeepAndRunOn(const Parts& parts, int lines) { return KeepAndRunOn(parts, lines, parts); }
    };
}

TEST_SUITE("Talk place") {
    TEST_CASE("It says the line again, and what happened before doesn't happen again") {
        Game game;
        CHECK(game.KeepAndRunOn({ { "Start", "- { Say: A, Send: Bell }\n- { Say: B, Send: Bell }\n- Say: C\n" } }, 2) == "start B bell C end ");
        CHECK(game.KeepAndRunOn({ { "Start", "- Say: A\n- Say: B\n- Answers: [{ Say: In, Then: [{ Say: Good }] }]\n- Say: C\n" } }, 2) == "start B ?In Good C end ");
        CHECK(game.KeepAndRunOn({ { "Start", "- Say: A\n" } }, 1) == "start A end ");
    }

    TEST_CASE("Answers that came alone come alone again") {
        Game game;
        CHECK(game.KeepAndRunOn({ { "Start", "- { Say: A, Send: Bell }\n- { Answers: [{ Say: In }], JumpTo: Shop }\n" }, { "Shop", "- Say: S\n" } }, 2) == "start  ?In S end ");
    }

    TEST_CASE("A line is said again although it is used up or its If is false by now, but only that one") {
        Game game;
        const Parts parts = { { "Start", "- { Say: A, Once: Run }\n- { Say: B, Once: ThisTalk, If: { IsOpen: true } }\n- { Say: C, If: { IsOpen: true } }\n- { Say: B, Once: ThisTalk }\n- Say: D\n" } };
        const Talk talk = Game::Start(parts);
        game.RunFrame();
        CHECK(talk.NextLine());
        game.RunFrame();
        const TalkPlace place = SaveAndLoad(talk.GetPlace());

        game.IsOpen = false;
        CHECK(game.RunOn(Game::Start(parts, place)) == "start B D end ");
        CHECK(game.RunOn(Game::Start(parts)) == "start B D end ");
    }

    TEST_CASE("It finds its way back out of Then, Else, a list, an answer and a visit") {
        Game game;
        const Parts parts = {
            { "Start", "- { Then: [{ Say: A }, { Say: B }], If: { IsOpen: true }, Send: Bell }\n"
                       "- { Then: [{ Say: Never }], If: { IsOpen: false }, Else: [{ Say: C }, { Say: D }] }\n"
                       "- { OneOf: [[{ Say: E }, { Say: F }]], Send: Bell }\n"
                       "- { Answers: [{ Say: In, Send: Bell, Then: [{ Say: G }, { Say: H }], Visit: Shop }], Send: Bell }\n"
                       "- Say: I\n" },
            { "Shop", "- Say: S\n- { JumpTo: Tea }\n" },
            { "Tea", "- Say: T\n" }
        };
        const std::string all = "A B bell C D E F bell F ?In bell G H S T bell I end ";
        const std::string lines[] = { "A ", "B ", "C ", "D ", "E ", "F bell F", " ?In ", "G ", "H ", "S ", "T ", "I " };
        for (int i = 0; i < (int)std::size(lines); i++) {
            CAPTURE(lines[i]);
            CHECK(game.KeepAndRunOn(parts, i + 1) == "start " + all.substr(all.find(lines[i])));
        }
    }

    TEST_CASE("In the middle of a step it goes on with what is left, and doesn't send again") {
        Game game;
        const Parts parts = { { "Start", "- { Say: A, Send: Bell }\n- { Answers: [{ Say: In, Send: Keep, Then: [{ Say: B }], JumpTo: Shop }] }\n" }, { "Shop", "- { Send: Keep, JumpTo: Tea }\n" }, { "Tea", "- Say: T\n" } };
        const Talk talk = Game::Start(parts);
        game.RunFrame();
        CHECK(talk.NextLine());
        game.RunFrame();
        CHECK(talk.Pick(0));
        CHECK(game.RunFrame() == "keep B ");
        CHECK(game.RunOn(Game::Start(parts, game.Kept)) == "start B keep T end ");
        CHECK(game.RunOn(Game::Start(parts, game.Kept)) == "start T end ");
    }

    TEST_CASE("Right after NextLine it is still the line, and right after Pick it is the picked answer") {
        Game game;
        const Parts parts = { { "Start", "- Say: A\n- { Answers: [{ Say: In, Once: ThisTalk, Send: Bell }], JumpTo: Start }\n- Say: B\n" } };
        const Talk talk = Game::Start(parts);
        game.RunFrame();
        CHECK(talk.Pick(0));
        const TalkPlace picked = SaveAndLoad(talk.GetPlace());
        talk.Stop();
        CHECK(game.RunOn(Game::Start(parts, picked)) == "start bell A B end ");

        const Talk last = Game::Start({ { "Start", "- Say: A\n" } });
        game.RunFrame();
        CHECK(last.NextLine());
        const TalkPlace gone = last.GetPlace();
        last.Stop();
        CHECK(game.RunOn(Game::Start({ { "Start", "- Say: A\n" } }, gone)) == "start A end ");
        CHECK(Game::Start({ { "Start", "- Say: A\n" } }, gone).GetPlace().Levels.back().IsAgain);
    }

    TEST_CASE("A message that waits is sent again only if it still waited") {
        Game game;
        const Listener walks = Events::Listen<DialogueSent>([&](const DialogueSent& sent) {
            if (sent.Is("Walk"))
                game.Box.Heard += "walk ";
        });
        const Parts parts = { { "Start", "- { Say: A, Send: Walk, Waits: true, JumpTo: Shop }\n" }, { "Shop", "- Say: S\n" } };
        const Talk talk = Game::Start(parts);
        game.RunFrame();
        CHECK(talk.NextLine());
        CHECK(game.RunFrame() == "walk ");
        const TalkPlace waiting = SaveAndLoad(talk.GetPlace());
        CHECK(talk.NextLine());
        const TalkPlace after = SaveAndLoad(talk.GetPlace());
        talk.Stop();

        CHECK(game.RunOn(Game::Start(parts, waiting)) == "start walk S end ");
        CHECK(game.RunOn(Game::Start(parts, after)) == "start S end ");
    }

    TEST_CASE("In a visit to another dialogue it comes back there, and what ThisTalk has used up is kept for each of them") {
        const TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        const std::string id = "22222222-3b54-4a86-9e0d-5c1b8a7f6e23";
        REQUIRE(SaveFile(folder / "assets/Chat.thebble", "Thebble: 1\nType: Dialogue\nId: " + id + "\nTypeVersion: 1\nCodeName: Chat\nData:\n  Parts:\n    Rain: [{ Say: Hello, Once: ThisTalk }, { Say: Rain }]\n"));
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));
        {
            Game game;
            const std::string visit = "- Visit: { Dialogue: " + id + ", Part: Rain }\n";
            CHECK(game.KeepAndRunOn({ { "Start", "- { Say: Hello, Once: ThisTalk }\n" + visit + visit + "- { Say: Hello, Once: ThisTalk }\n- Say: Bye\n" } }, 3) == "start Rain Rain Bye end ");
        }

        AssetManager::Open(folder / "missing", "raw");
    }
}
