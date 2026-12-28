#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>

#include "error_log.h"
#include "talk_box.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Cave );
    Str( Lake );

    Ref<Dialogue> MakeHello() {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->AddPart("Start").Say("Hello").Say("Bye");
        return dialogue;
    }

    class Smith : public NativeScript {
    public:
        Talk Greet(const TalkOptions& options = {}) { return StartDialogue(MakeHello(), options); }
        Ref<Dialogue> GetGreeting() const { return MakeHello(); }
    };

    class Trigger : public NativeScript {
    public:
        std::function<void()> OnEachUpdate;

    protected:
        void OnUpdate(float ts) override {
            if (OnEachUpdate)
                OnEachUpdate();
        }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() { StartDialogue(MakeHello()); }
    };

    class TooLate : public NativeScript {
    protected:
        void OnDestroy() override { StartDialogue(MakeHello()); }
    };

    class Menu : public AppState {
    public:
        explicit Menu(bool pausesBelow = false) { PausesBelow = pausesBelow; }

        Talk Greet(const TalkOptions& options = {}) { return StartDialogue(MakeHello(), options); }
        void OnAttach() override { Greeting = Greet(); }

        Talk Greeting;
    };

    class TalkState : public AppState, public EventListener<DialogueSaid> {
    public:
        void OnAttach() override { Words = &AddScreen("Talk").Add<Label>(""); }

        void OnEvent(const DialogueSaid& said) override {
            REQUIRE(Words);
            Words->Text = said.Line.Words;
        }

        Label* Words = nullptr;
    };

    class Radio : public Layer {
    public:
        void Play(const TalkOptions& options = {}) { Playing = StartDialogue(MakeHello(), options); }

        Talk Playing;
    };

    struct Game {
        Game() {
            Scenes::Use({ { Str::Cave, [](Scene&) {} }, { Str::Lake, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
            Scenes::Start();
            Scenes::ApplySwitch();
        }

        ~Game() {
            AppStates::Shutdown();
            Dialogues::Shutdown();
            Scenes::Shutdown();
        }
    };

    template<typename T>
    Entity AddScript() {
        Entity entity = Scenes::GetCurrent()->CreateEntity("Smith");
        entity.AddComponent<NativeScriptComponent>().Bind<T>();
        return entity;
    }

    void CheckOnly(const ErrorLog& log, const std::string& expected) {
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("Talk owners") {
    TEST_CASE("A script goes, and its talk ends in the same frame, without OnDone") {
        Game game;
        TalkBox box;
        const Entity smith = AddScript<Smith>();
        RunTalkFrame();

        int done = 0;
        const Talk talk = smith.GetScript<Smith>()->Greet({ .Speakers = { { "Smith", smith } }, .OnDone = [&] { done++; } });
        RunTalkFrame();
        CHECK(box.Heard == "start Hello ");

        Scenes::GetCurrent()->RemoveEntity(smith);
        CHECK_FALSE(talk.IsRunning());
        CHECK(box.Heard == "start Hello ");
        RunTalkFrame();
        CHECK(box.Heard == "start Hello stopped ");
        CHECK(done == 0);
    }

    TEST_CASE("A script or a state that is called starts its own, so OnDone comes when the caller is gone") {
        Game game;
        const Ref<Menu> menu = CreateRef<Menu>();
        AppStates::Push(menu);
        AppStates::ApplyChanges();
        menu->Greeting.Stop();

        const Entity smith = AddScript<Smith>(), trigger = AddScript<Trigger>();
        RunTalkFrame();
        const WarningLog warnings;
        const Listener goesOn = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { said.Talk.NextLine(); });

        int done = 0;
        trigger.GetScript<Trigger>()->OnEachUpdate = [&] {
            smith.GetScript<Smith>()->Greet({ .OnDone = [&] { done++; } });
            menu->Greet({ .OnDone = [&] { done += 10; } });
            Scenes::GetCurrent()->RemoveEntity(trigger);
        };
        for (int i = 0; i < 4; i++)
            RunTalkFrame();

        CHECK_FALSE(trigger.IsValid());
        CHECK(done == 11);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("A script that starts a talk of the scene and is gone before the end isn't told, and a warning says so if another one was asked") {
        Game game;
        const Entity smith = AddScript<Smith>();
        const Listener goesOn = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { said.Talk.NextLine(); });
        for (const bool asksAnother : { false, true }) {
            TalkBox box;
            const Entity trigger = AddScript<Trigger>();
            RunTalkFrame();

            int done = 0;
            const WarningLog warnings;
            trigger.GetScript<Trigger>()->OnEachUpdate = [&] {
                const TalkOptions options = { .OnDone = [&] { done++; } };
                if (asksAnother)
                    Scenes::GetCurrent()->StartDialogue(smith.GetScript<Smith>()->GetGreeting(), options);
                else
                    Scenes::GetCurrent()->StartDialogue(MakeHello(), options);

                Scenes::GetCurrent()->RemoveEntity(trigger);
            };
            for (int i = 0; i < 4; i++)
                RunTalkFrame();

            CHECK(box.Heard == "start Hello Bye end ");
            CHECK(done == 0);
            CHECK(warnings.Warnings.size() == (asksAnother ? 1 : 0));
        }
    }

    TEST_CASE("One who hears the end can remove the owner, and then OnDone doesn't come") {
        Game game;
        TalkBox box;
        const Entity smith = AddScript<Smith>();
        RunTalkFrame();

        int done = 0;
        const Ref<Radio> radio = CreateRef<Radio>();
        LayerStack layers;
        layers.PushLayer(radio);
        radio->Play({ .OnDone = [&] { done++; } });
        smith.GetScript<Smith>()->Greet({ .OnDone = [&] { done++; } });

        const WarningLog warnings;
        const Listener goesOn = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { said.Talk.NextLine(); });
        const Listener removes = Events::Listen<DialogueEnded>([&](const DialogueEnded& ended) {
            if (ended.Talk == radio->Playing)
                layers.PopLayer(radio);
            else
                Scenes::GetCurrent()->RemoveEntity(smith);
        });
        for (int i = 0; i < 3; i++)
            RunTalkFrame();

        CHECK(box.Heard.ends_with("end end "));
        CHECK_FALSE(smith.IsValid());
        CHECK(done == 0);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("One of a layer ends when it is popped, and one of a state when another takes its place") {
        Game game;
        const Ref<Radio> radio = CreateRef<Radio>();
        LayerStack layers;
        layers.PushLayer(radio);
        radio->Play();
        CHECK(radio->Playing.IsRunning());
        layers.PopLayer(radio);
        CHECK_FALSE(radio->Playing.IsRunning());

        const Ref<Menu> menu = CreateRef<Menu>(), next = CreateRef<Menu>();
        AppStates::Push(menu);
        AppStates::ApplyChanges();
        AppStates::Swap(menu, next);
        AppStates::ApplyChanges();
        CHECK_FALSE(menu->Greeting.IsRunning());
        CHECK(next->Greeting.IsRunning());
    }

    TEST_CASE("One who listens can remove the owner in the middle") {
        Game game;
        TalkBox box;
        const Entity smith = AddScript<Smith>();
        RunTalkFrame();
        smith.GetScript<Smith>()->Greet();

        const Listener listener = Events::Listen<DialogueStarted>([&](const DialogueStarted&) { Scenes::GetCurrent()->RemoveEntity(smith); });
        RunTalkFrame();
        CHECK(box.Heard == "start stopped ");
    }

    TEST_CASE("A script without a scene, or one that goes, can't start one") {
        Game game;
        TalkBox box;
        {
            const ErrorLog log;
            AddScript<TooEarly>();
            RunTalkFrame();
            CheckOnly(log, "calls StartDialogue in its constructor");
        }

        const Entity late = AddScript<TooLate>();
        RunTalkFrame();
        {
            const ErrorLog log;
            Scenes::GetCurrent()->RemoveEntity(late);
            CheckOnly(log, "calls StartDialogue when it is already removed");
        }
        RunTalkFrame();
        CHECK(box.Heard.empty());
    }

    TEST_CASE("One of a state goes on in another scene, and ends with the state") {
        Game game;
        TalkBox box;
        const Ref<Menu> menu = CreateRef<Menu>();
        {
            const ErrorLog log;
            CHECK_FALSE(menu->Greet().IsRunning());
            CheckOnly(log, "calls StartDialogue before it is on");
        }

        AppStates::Push(menu);
        AppStates::ApplyChanges();
        RunTalkFrame();
        REQUIRE(Scenes::Switch(Str::Lake));
        RunTalkFrame();
        CHECK(menu->Greeting.IsRunning());

        menu->Close();
        RunTalkFrame();
        CHECK_FALSE(menu->Greeting.IsRunning());
        CHECK(box.Heard == "start Hello ");
        RunTalkFrame();
        CHECK(box.Heard == "start Hello stopped ");
    }

    TEST_CASE("An entity of a scene that was left isn't kept by a talk of a state") {
        Game game;
        TalkBox box;
        class Guide : public AppState {
        public:
            Talk Greet(const Entity& speaker) {
                const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
                dialogue->AddPart("Start").Say("Smith", "Hello").Say("Smith", "Bye");
                return StartDialogue(dialogue, { .Speakers = { { "Smith", speaker } } });
            }
        };

        const Ref<Guide> guide = CreateRef<Guide>();
        AppStates::Push(guide);
        AppStates::ApplyChanges();

        const Entity smith = Scenes::GetCurrent()->CreateEntity("Smith");
        Talk talk = guide->Greet(smith);
        RunTalkFrame();
        CHECK(talk.GetLine().SpeakerEntity == smith);

        REQUIRE(Scenes::Switch(Str::Lake));
        Scenes::ApplySwitch();
        CHECK_FALSE(talk.GetLine().SpeakerEntity);
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Hello Smith:Bye ");
        CHECK_FALSE(talk.GetLine().SpeakerEntity);
    }

    TEST_CASE("A talk goes on over a paused scene") {
        Game game;
        TalkBox box;
        AppStates::Push(CreateRef<Menu>(true));
        AppStates::ApplyChanges();
        CHECK(Scenes::IsPaused());

        Talk talk = Scenes::GetCurrent()->StartDialogue(MakeHello());
        RunTalkFrame();
        CHECK(box.Heard == "start Hello start Hello ");
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Hello start Hello Bye ");
    }

    TEST_CASE("The state that shows a talk is on before the first line") {
        Game game;
        const Ref<TalkState> state = CreateRef<TalkState>();
        Listener onStarted;
        Talk talk;
        SUBCASE("Pushed right before the talk") {
            AppStates::Push(state);
            talk = Scenes::GetCurrent()->StartDialogue(MakeHello());
        }
        SUBCASE("Pushed when the talk begins") {
            onStarted = Events::Listen<DialogueStarted>([&](const DialogueStarted&) { AppStates::Push(state); });
            talk = Scenes::GetCurrent()->StartDialogue(MakeHello());
        }

        RunTalkFrame();
        REQUIRE(state->Words);
        CHECK(talk.IsRunning());
        CHECK(state->Words->Text.Get().Get() == "");

        RunTalkFrame();
        CHECK(state->Words->Text.Get().Get() == "Hello");
    }

    TEST_CASE("A state that is pushed in the middle of a talk is on before the next line") {
        Game game;
        const Ref<TalkState> state = CreateRef<TalkState>();
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->AddPart("Start").Send("ShowBox").Say("Hello");
        const Listener pushes = Events::Listen<DialogueSent>([&](const DialogueSent& sent) {
            if (sent.Is("ShowBox"))
                AppStates::Push(state);
        });

        Scenes::GetCurrent()->StartDialogue(dialogue);
        RunTalkFrame();
        REQUIRE(state->Words);
        CHECK(state->Words->Text.Get().Get() == "");
        RunTalkFrame();
        CHECK(state->Words->Text.Get().Get() == "Hello");
    }

    TEST_CASE("A state that is pushed or popped again in every frame doesn't hold up a talk") {
        Game game;
        TalkBox box;
        const Ref<AppState> gameOver = CreateRef<AppState>();
        const Entity trigger = AddScript<Trigger>();
        RunTalkFrame();
        bool isPushed = false;
        SUBCASE("Pushed") { isPushed = true; }
        SUBCASE("Popped") {}
        trigger.GetScript<Trigger>()->OnEachUpdate = [&] { isPushed ? AppStates::Push(gameOver) : AppStates::Pop(gameOver); };
        RunTalkFrame();

        Scenes::GetCurrent()->StartDialogue(MakeHello());
        RunTalkFrame();
        CHECK(box.Heard == "start Hello ");
        CHECK(AppStates::GetFromBottom().size() == (isPushed ? 1 : 0));
    }

    TEST_CASE("A talk that is stopped when it begins ends in the same frame, also while a state waits") {
        Game game;
        TalkBox box;
        const Listener onStarted = Events::Listen<DialogueStarted>([](const DialogueStarted& started) {
            AppStates::Push(CreateRef<AppState>());
            Talk(started.Talk).Stop();
        });
        Scenes::GetCurrent()->StartDialogue(MakeHello());
        RunTalkFrame();
        CHECK(box.Heard == "start stopped ");
    }
}
