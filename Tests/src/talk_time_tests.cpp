#include <doctest/doctest.h>

#include <string>

#include <Thane.h>
#include <Core/AppSteps.h>
#include <Utils/FileIO.h>

#include "talk_box.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Cave );

    class Menu : public AppState {
    public:
        explicit Menu(bool pausesBelow = false) { PausesBelow = pausesBelow; }

        Talk Greet(const Ref<Dialogue>& dialogue, const TalkOptions& options = {}) { return StartDialogue(dialogue, options); }
    };

    class Radio : public NativeScript {
    public:
        Talk Play(const Ref<Dialogue>& dialogue) { return StartDialogue(dialogue); }
        Talk Play(const std::string& name) { return StartDialogue(name); }
        void PlayInSequence(const Ref<Dialogue>& dialogue) { StartSequence().Talk(dialogue); }
    };

    struct Game {
        TalkBox Box;

        Game() {
            Scenes::Use({ { Str::Cave, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
            Scenes::Start();
            Scenes::ApplySwitch();
        }

        ~Game() {
            AppStates::Shutdown();
            Dialogues::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
        }

        std::string RunFrame(float seconds) {
            Box.Heard.clear();
            RunAppFrame(seconds, 0.25f, 10, [](float) {});

            return Box.Heard;
        }

        static Ref<Menu> Push(bool pausesBelow = false) {
            const Ref<Menu> menu = CreateRef<Menu>(pausesBelow);
            AppStates::Push(menu);
            AppStates::ApplyChanges();

            return menu;
        }
    };

    Ref<Dialogue> MakeDialogue(const DialogueSteps& start) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->AddPart("Start") = start;
        return dialogue;
    }

    Ref<Dialogue> MakeRadio() { return MakeDialogue(DialogueSteps().Say("A").Seconds(1.0f).Say("B")); }
}

TEST_SUITE("Talk time") {
    TEST_CASE("A line goes on by itself, and its time begins when it is said") {
        Game game;
        const Talk talk = Scenes::GetCurrent()->StartDialogue(MakeRadio());
        CHECK(game.RunFrame(5.0f) == "start A ");
        CHECK(talk.GetSecondsLeft() == 1.0f);

        CHECK(game.RunFrame(0.75f).empty());
        CHECK(talk.GetSecondsLeft() == 0.25f);
        CHECK(game.RunFrame(0.25f) == "B ");
        CHECK(talk.GetSecondsLeft() == 0.0f);
        CHECK(game.RunFrame(100.0f).empty());
    }

    TEST_CASE("After NextLine the time of the last line doesn't count for the next one") {
        Game game;
        const Talk talk = Scenes::GetCurrent()->StartDialogue(MakeRadio());
        game.RunFrame(0.5f);
        CHECK(talk.NextLine());
        CHECK(talk.GetSecondsLeft() == 0.0f);
        CHECK(game.RunFrame(0.5f) == "B ");
        CHECK(game.RunFrame(5.0f).empty());
    }

    TEST_CASE("It is slower and stands still with the scene, but not with the app's time") {
        Game game;
        Scenes::GetCurrent()->StartDialogue(MakeRadio());
        Scenes::GetCurrent()->StartDialogue(MakeRadio(), { .UsesAppTime = true });
        game.RunFrame(0.5f);

        Scenes::GetCurrent()->ChangeSpeed(0.5f);
        CHECK(game.RunFrame(1.0f) == "B ");
        CHECK(game.RunFrame(0.75f).empty());
        CHECK(game.RunFrame(0.25f) == "B ");

        const Talk talk = Scenes::GetCurrent()->StartDialogue(MakeRadio());
        game.RunFrame(1.0f);
        Game::Push(true);
        CHECK(game.RunFrame(5.0f).empty());
        CHECK(talk.GetSecondsLeft() == 1.0f);
        CHECK(talk.NextLine());
        CHECK(game.RunFrame(1.0f) == "B ");
    }

    TEST_CASE("One of a state has the app's time, and stands still under a state that pauses") {
        Game game;
        const Ref<Menu> menu = Game::Push();
        const Talk talk = menu->Greet(MakeRadio());
        menu->Greet(MakeRadio(), { .UsesAppTime = true });
        Scenes::GetCurrent()->ChangeSpeed(0.0f);
        game.RunFrame(0.5f);
        CHECK(game.RunFrame(0.5f).empty());
        CHECK(talk.GetSecondsLeft() == 0.5f);

        Game::Push(true);
        CHECK(game.RunFrame(5.0f) == "B ");
        CHECK(talk.GetSecondsLeft() == 0.5f);
    }

    TEST_CASE("One of a script stands still with its scene, also if it was started by its name") {
        const TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        REQUIRE(SaveFile(folder / "assets/Radio.thebble", "Thebble: 1\nType: Dialogue\nId: 22222222-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nCodeName: Radio\nData:\n  Parts:\n    Start: [{ Say: A, Seconds: 1 }, { Say: B }]\n"));
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));
        {
            Game game;
            Entity entity = Scenes::GetCurrent()->CreateEntity("Radio");
            entity.AddComponent<NativeScriptComponent>().Bind<Radio>();
            game.RunFrame(0.5f);

            for (const bool isByName : { false, true }) {
                const Talk talk = isByName ? entity.GetScript<Radio>()->Play("Radio") : entity.GetScript<Radio>()->Play(MakeRadio());
                CHECK(game.RunFrame(0.5f) == "start A ");
                Scenes::GetCurrent()->ChangeSpeed(0.0f);
                CHECK(game.RunFrame(5.0f).empty());
                CHECK(talk.GetSecondsLeft() == 1.0f);
                talk.Stop();
                Scenes::GetCurrent()->ChangeSpeed(1.0f);
            }
        }

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("One of a script follows the speed of its entity, as its timers do") {
        Game game;
        Entity parent = Scenes::GetCurrent()->CreateEntity("Car");
        Entity entity = Scenes::GetCurrent()->CreateEntity("Radio");
        entity.SetParent(parent);
        entity.AddComponent<NativeScriptComponent>().Bind<Radio>();
        parent.AddComponent<SpeedComponent>(0.5f);
        game.RunFrame(0.5f);

        const Talk slow = entity.GetScript<Radio>()->Play(MakeRadio());
        const Talk ofScene = Scenes::GetCurrent()->StartDialogue(MakeRadio());
        game.RunFrame(0.5f);
        game.RunFrame(0.5f);
        CHECK(slow.GetSecondsLeft() == 0.75f);
        CHECK(ofScene.GetSecondsLeft() == 0.5f);

        parent.GetComponent<SpeedComponent>().Speed = 0.0f;
        game.RunFrame(0.5f);
        CHECK(slow.GetSecondsLeft() == 0.75f);

        parent.GetComponent<SpeedComponent>().Speed = 1.0f;
        parent.GetComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        Scenes::GetCurrent()->ChangeSpeed(0.0f);
        game.RunFrame(0.5f);
        CHECK(slow.GetSecondsLeft() == 0.25f);

        Game::Push(true);
        game.RunFrame(0.5f);
        CHECK(slow.GetSecondsLeft() == 0.25f);
    }

    TEST_CASE("Also one in a sequence of the script") {
        Game game;
        Entity entity = Scenes::GetCurrent()->CreateEntity("Radio");
        entity.AddComponent<NativeScriptComponent>().Bind<Radio>();
        entity.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        game.RunFrame(0.5f);

        entity.GetScript<Radio>()->PlayInSequence(MakeRadio());
        game.RunFrame(0.5f);
        Scenes::GetCurrent()->ChangeSpeed(0.0f);
        CHECK(game.RunFrame(0.5f).empty());
        CHECK(game.RunFrame(0.5f) == "B ");
    }

    TEST_CASE("Answers have their time and not that of the line, and then none is picked") {
        Game game;
        const DialogueSteps steps = DialogueSteps().Say("Well?").Seconds(1.0f).Answers({ Answer("In") }).Seconds(3.0f).Say("Late");
        const Talk talk = Scenes::GetCurrent()->StartDialogue(MakeDialogue(steps));
        CHECK(game.RunFrame(1.0f) == "start Well? ?In ");
        CHECK(talk.GetSecondsLeft() == 3.0f);
        CHECK(game.RunFrame(2.0f).empty());
        CHECK(game.RunFrame(1.0f) == "Late ");
        CHECK(talk.GetAnswers().empty());
        CHECK_FALSE(talk.Pick(0));

        const Talk patient = Scenes::GetCurrent()->StartDialogue(MakeDialogue(DialogueSteps().Say("Well?").Seconds(1.0f).Answers({ Answer("In") })));
        game.RunFrame(1.0f);
        CHECK(game.RunFrame(100.0f).empty());
        CHECK(patient.Pick(0));
    }

    TEST_CASE("Picked at the last moment, the answer counts") {
        Game game;
        const Talk talk = Scenes::GetCurrent()->StartDialogue(MakeDialogue(DialogueSteps().Answers({ Answer("In").Then(DialogueSteps().Say("Good")) }).Seconds(1.0f).Say("Late")));
        game.RunFrame(1.0f);
        CHECK(talk.Pick(0));
        CHECK(game.RunFrame(1.0f) == "Good ");
    }
}
