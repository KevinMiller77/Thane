#include <doctest/doctest.h>

#include <map>
#include <optional>
#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueReader.h>
#include <Dialogue/RunningTalk.h>
#include <Storage/FieldsYAML.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "talk_box.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace KeptTalks {
    struct Memory {
        TalkPlace Place;
    };
}

namespace {
    Str( Smith );
    Str( Shop  );

    using Parts = std::map<std::string, std::string>;

    using KeptTalks::Memory;

    std::string Save(const TalkPlace& place) { return YAML::Dump(SaveValue(Memory { place })); }

    TalkPlace Load(const std::string& saved) {
        Memory loaded;
        LoadValue(YAML::Load(saved), loaded);
        return loaded.Place;
    }

    TalkPlace SaveAndLoad(const TalkPlace& place) { return Load(Save(place)); }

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

    TEST_CASE("Answers that came alone come again with the line before them") {
        Game game;
        CHECK(game.KeepAndRunOn({ { "Start", "- { Say: A, Send: Bell }\n- { Answers: [{ Say: In }], JumpTo: Shop }\n" }, { "Shop", "- Say: S\n" } }, 2) == "start A ?In S end ");

        const Parts parts = { { "Start", "- { By: Smith, Say: { Text: \"{Gold} coins?\", Values: { Gold: 20 } }, Notes: { Mood: Angry }, Send: Bell }\n- Answers: [{ Say: In }]\n" } };
        const Talk talk = Game::Start(parts);
        game.RunFrame();
        const TalkPlace atLine = talk.GetPlace();
        CHECK(Save(atLine).find("Angry") == std::string::npos);
        CHECK(talk.NextLine());
        game.RunFrame();
        const TalkPlace place = SaveAndLoad(talk.GetPlace());
        talk.Stop();

        const Talk again = Game::Start(parts, place);
        CHECK(game.RunFrame() == "start Smith:20 coins? ?In ");
        CHECK(again.GetLine().Notes.at("Mood") == "Angry");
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
        const std::string lines[] = { "A ", "B ", "C ", "D ", "E ", "F bell F", "F ?In ", "G ", "H ", "S ", "T ", "I " };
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

    TEST_CASE("Of two answers with the same words it is the one that was picked, also if the file has changed") {
        Game game;
        game.IsOpen = false;
        const std::string answers = "{ Say: Buy, If: { IsOpen: true }, Then: [{ Say: Rich }] }, { Say: Buy, If: { IsOpen: false }, Send: Keep, Then: [{ Say: Poor }, { Say: Poorer }] }] }\n- Say: Last\n";
        const Parts parts = { { "Start", "- Say: Well?\n- { Answers: [" + answers } };
        const Parts changed = { { "Start", "- Say: Well?\n- { Answers: [{ Say: No }, " + answers } };
        CHECK(game.KeepAndRunOn(parts, 2) == "start Poor Poorer Last end ");
        CHECK(game.KeepAndRunOn(parts, 3) == "start Poorer Last end ");
        CHECK(game.KeepAndRunOn(parts, 3, changed) == "start Poorer Last end ");
        CHECK(game.RunOn(Game::Start(parts, game.Kept)) == "start Poor Poorer Last end ");

        const Talk talk = Game::Start(parts);
        game.RunFrame();
        CHECK(talk.Pick(0));
        const TalkPlace picked = SaveAndLoad(talk.GetPlace());
        talk.Stop();
        CHECK(game.RunOn(Game::Start(parts, picked)) == "start keep Poor Poorer Last end ");
        CHECK(game.RunOn(Game::Start(changed, picked)) == "start keep Poor Poorer Last end ");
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
        CHECK(Save(Game::Start({ { "Start", "- Say: A\n" } }, gone).GetPlace()) == Save(gone));
    }

    TEST_CASE("A line that an update puts into an If is only said again if the talk comes there") {
        Game game;
        const Parts parts = { { "Start", "- Say: A\n- { Say: B, Once: ThisTalk }\n- Say: C\n" } };
        const auto runWith = [&](bool isOpen, const char* step) {
            game.IsOpen = isOpen;
            return game.KeepAndRunOn(parts, 2, { { "Start", std::string("- Say: A\n") + step + "- Say: C\n" } });
        };

        const char* inThen = "- { Then: [{ Say: New }, { Say: B, Once: ThisTalk }], If: { IsOpen: true }, Else: [{ Say: No }] }\n";
        CHECK(runWith(true, inThen) == "start B C end ");
        CHECK(runWith(false, inThen) == "start No C end ");

        const char* inElse = "- { Then: [{ Say: Yes }], If: { IsOpen: true }, Else: [{ Say: B, Once: ThisTalk }] }\n";
        CHECK(runWith(true, inElse) == "start Yes C end ");
        CHECK(runWith(false, inElse) == "start B C end ");

        CHECK(runWith(true, "- { OneOf: [[{ Say: B, Once: ThisTalk }]] }\n") == "start B C end ");
        CHECK(runWith(false, "- { Then: [{ Say: B }], If: { IsOpen: true } }\n- { Say: B, Once: ThisTalk }\n") == "start C end ");
    }

    TEST_CASE("A broken place of a line without its words begins at the first step") {
        Game game;
        const std::string saved = "Place: { Dialogue: Smith, Levels: [{ Part: Start, IsAgain: true }] }";
        const Talk talk = Game::Start({ { "Start", "[]" } }, Load(saved));
        CHECK(Save(talk.GetPlace()) == Save(Load(saved)));
        talk.Stop();
        CHECK(game.RunOn(Game::Start({ { "Start", "[]" } }, Load(saved))) == "start end ");
        CHECK(game.RunOn(Game::Start({ { "Start", "- { Say: A, If: { IsOpen: false } }\n- Say: B\n" } }, Load(saved))) == "start B end ");
    }

    TEST_CASE("A message that waits is sent again only if it still waited") {
        Game game;
        std::optional<DialogueSent> walk;
        const Listener walks = Events::Listen<DialogueSent>([&](const DialogueSent& sent) {
            if (!sent.Is("Walk"))
                return;

            game.Box.Heard += "walk ";
            walk = sent;
        });
        const Parts parts = { { "Start", "- { Say: A, Send: Walk, Waits: true, JumpTo: Shop }\n" }, { "Shop", "- Say: S\n" } };
        const Talk talk = Game::Start(parts);
        game.RunFrame();
        CHECK(talk.NextLine());
        CHECK(game.RunFrame() == "walk ");
        const TalkPlace waiting = SaveAndLoad(talk.GetPlace());
        CHECK(walk->Done());
        const TalkPlace after = SaveAndLoad(talk.GetPlace());
        talk.Stop();

        const Talk again = Game::Start(parts, waiting);
        CHECK(game.RunFrame() == "start walk ");
        CHECK(walk->Done());
        CHECK(game.RunOn(again) == "S end ");
        CHECK(game.RunOn(Game::Start(parts, after)) == "start S end ");
    }

    TEST_CASE("Steps that are added above don't move it, and of two with the same words it is the right one") {
        Game game;
        const Parts parts = { { "Start", "- Say: A\n- { Then: [{ Say: B }, { Say: Hm }, { Say: Hm }, { Say: C }], If: { IsOpen: true } }\n" } };
        const Parts changed = { { "Start", "- Say: New\n- Send: Bell\n- Say: A\n- { Then: [{ Say: Newer }, { Say: B }, { Say: Hm }, { Say: Newest }, { Say: Hm }, { Say: C }], If: { IsOpen: true } }\n- Say: Last\n" } };
        CHECK(game.KeepAndRunOn(parts, 2, changed) == "start B Hm Newest Hm C Last end ");
        CHECK(game.KeepAndRunOn(parts, 3, changed) == "start Hm Newest Hm C Last end ");
        CHECK(game.KeepAndRunOn(parts, 4, changed) == "start Hm C Last end ");
    }

    TEST_CASE("Nor do lists and answers that are added above") {
        Game game;
        const Parts parts = { { "Start", "- { OneOf: [[{ Say: A }, { Say: B }]] }\n- Answers: [{ Say: In, Then: [{ Say: C }, { Say: D }] }]\n" } };
        const Parts changed = { { "Start", "- { OneOf: [[{ Say: X }], [{ Say: Y }, { Say: A }, { Say: B }]] }\n- Answers: [{ Say: Out }, { Say: In, Then: [{ Say: Z }, { Say: C }, { Say: D }] }]\n- Say: Last\n" } };
        CHECK(game.KeepAndRunOn(parts, 1, changed) == "start A B ?Out ?In Last end ");
        CHECK(game.KeepAndRunOn(parts, 3, changed) == "start C D Last end ");
    }

    TEST_CASE("A step that is gone is a warning, and it goes on at the beginning of its part, or of the talk") {
        Game game;
        const Parts parts = { { "Start", "- { Say: A, Visit: Shop }\n- Say: Last\n" }, { "Shop", "- Say: S\n- { Then: [{ Say: T }], If: { IsOpen: true } }\n" } };
        const auto runWith = [&](const char* start, const char* shop) {
            const WarningLog log;
            Parts changed = { { "Start", start } };
            if (shop)
                changed[Str::Shop] = shop;

            const std::string heard = game.KeepAndRunOn(parts, 3, changed);
            CHECK(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find("Smith has changed since the place was kept") != std::string::npos);
            return heard;
        };

        CHECK(runWith("- { Say: A, Visit: Shop }\n- Say: Last\n", "- Say: S\n- { Then: [{ Say: U }], If: { IsOpen: true } }\n") == "start S U Last end ");
        CHECK(runWith("- { Say: A, Visit: Shop }\n- Say: Last\n", "- Say: S\n") == "start S Last end ");
        CHECK(runWith("- { Say: A }\n- Say: Last\n", nullptr) == "start A Last end ");
        CHECK(runWith("- { Say: Z }\n- Say: Last\n", "- Say: S\n") == "start Z Last end ");
    }

    TEST_CASE("In a save it is short, because what is as usual isn't written") {
        Game game;
        const Talk talk = Game::Start({ { "Start", "- { Then: [{ Say: A, Once: ThisTalk }], If: { IsOpen: true } }\n" } });
        game.RunFrame();
        CHECK(Save(talk.GetPlace()) == "Place:\n  Dialogue: Smith\n  Levels:\n    - Part: Start\n      Step: A\n    - Kind: Then\n      Step: A\n      IsAgain: true\n  UsedUp:\n    Smith:\n      - A");

        CHECK(SaveAndLoad(TalkPlace()).IsEmpty());
        CHECK(Load("Place: {}").IsEmpty());
        CHECK(Load("Place: { Dialogue: Smith }").IsEmpty());
        CHECK_THROWS_AS(Load("Place: { Dialogue: Smith, Levels: 3 }"), YAML::Exception);
    }

    TEST_CASE("One of another dialogue is an error, and an empty one is the start") {
        Game game;
        CHECK_FALSE(Game::Start({ { "Start", "- Say: A\n- Say: B\n" } }).GetPlace().IsEmpty());
        CHECK(Talk().GetPlace().IsEmpty());
        CHECK(game.RunOn(Game::Start({ { "Start", "- Say: A\n" } }, TalkPlace())).ends_with("A end "));

        const ErrorLog log;
        const Talk talk = Game::Start({ { "Start", "- Say: A\n" } }, Load("Place: { Dialogue: Baker, Levels: [{ Part: Start }] }"));
        CHECK(game.RunOn(talk) == "start A end ");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("The place is one of Baker, so Smith begins at its start") != std::string::npos);
    }

    TEST_CASE("It fits the save it is in, if it is kept at a line or by a message that waits") {
        const TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        REQUIRE(SaveFile(folder / "assets/Facts.thebble", "Thebble: 1\nType: DataTable\nId: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nData:\n  Row: KnownVariable\n  Rows:\n    Gold: { Default: 0 }\n"));
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));
        Scenes::Use({ { "Cave", [](Scene&) {} } }, Scenes::GetID("Cave"));
        Saves::Use(folder.Path());
        Saves::Start("");
        Scenes::Start();
        Scenes::ApplySwitch();

        const auto keep = [](const Talk& talk) {
            Storage::Get(Lifetime::Playthrough).GetPart<Memory>().Place = talk.GetPlace();
            REQUIRE(Saves::Write("Slot1"));
        };
        const auto endFrame = [] {
            Saves::ApplyRequests();
            Scenes::ApplySwitch();
        };
        const Parts parts = { { "Start", "- Say: A\n- { Send: SaveGame, Waits: true }\n- Add: { Gold: 100 }\n- { Say: B, Once: Playthrough }\n- Say: C\n" } };
        enum class Way { ByMessage, ByMessageWhileSkipping, AtLine };
        for (const Way way : { Way::ByMessage, Way::ByMessageWhileSkipping, Way::AtLine }) {
            const bool isAtLine = way == Way::AtLine;
            Game game;
            std::optional<Listener> keeps;
            if (isAtLine)
                keeps = Events::Listen<DialogueSaid>([&](const DialogueSaid& said) { keep(said.Talk); });

            const Listener saves = Events::Listen<DialogueSent>([&](const DialogueSent& sent) {
                if (!sent.Is("SaveGame"))
                    return;

                CHECK(sent.Done());
                if (!isAtLine)
                    keep(sent.Talk);
            });

            const Talk talk = Game::Start(parts);
            const int frames = isAtLine ? 3 : 2;
            for (int i = 0; i < frames; i++) {
                game.RunFrame();
                endFrame();
                way == Way::ByMessageWhileSkipping ? talk.Skip() : talk.NextLine();
            }
            keeps.reset();
            game.RunOn(talk);

            REQUIRE(Saves::Load("Slot1"));
            endFrame();
            CHECK(game.RunOn(Game::Start(parts, Storage::Get(Lifetime::Playthrough).GetPart<Memory>().Place)) == "start B C end ");
            CHECK(Storage::Get(Lifetime::Playthrough).GetValues().Get("Gold", 0) == 100);
        }

        Saves::Shutdown();
        Scenes::Shutdown();
        AssetManager::Open(folder / "missing", "raw");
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
