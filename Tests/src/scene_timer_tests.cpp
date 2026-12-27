#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <utility>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );
    Str( Jump  );

    std::string s_Heard;
    std::function<void(Scene& scene)> s_BuildHouse;

    std::function<void()> Note(char letter) {
        return [letter] { s_Heard += letter; };
    }

    class Hero : public NativeScript {
    public:
        std::function<void()> OnEachUpdate = Note('u');
        std::function<void()> OnEachStep, OnJump, OnEnd;

        TimeHandle WaitInScene(float seconds) { return GetScene()->After(seconds, Note('a')); }

    protected:
        void OnCreate() override {
            s_Heard += 'c';
            Listen(Str::Jump, ActionMoment::Started, [this] { Run(OnJump); });
        }

        void OnFixedUpdate(float dt) override { Run(OnEachStep); }
        void OnUpdate(float ts) override { OnEachUpdate(); }
        void OnDestroy() override { Run(OnEnd); }

    private:
        static void Run(const std::function<void()>& function) {
            if (function)
                function();
        }
    };

    struct Going {};

    class PauseMenu : public AppState {
    public:
        PauseMenu() { PausesBelow = true; }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            Ref<ActionSet> keys = CreateRef<ActionSet>();
            keys->Add({ Str::Jump, { KeyCode::Space } });
            Actions::Push(keys);

            Scenes::Use({ { Str::Town, [](Scene& scene) {} }, { Str::House, [](Scene& scene) { s_BuildHouse(scene); } } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            s_Heard.clear();
            s_BuildHouse = [](Scene& scene) {};
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static Scene& GetScene() { return *Scenes::GetCurrent(); }

        static std::string RunFrame(float ts) {
            s_Heard.clear();
            RunAppFrame(ts, 0.25f, 10, [](float dt) {});

            return s_Heard;
        }

        static Entity AddHero() {
            Entity hero = GetScene().CreateEntity("Hero");
            hero.AddComponent<NativeScriptComponent>().Bind<Hero>();

            return hero;
        }
    };
}

TEST_SUITE("Scene timers") {
    TEST_CASE("They come right before the scripts' OnUpdate, after the steps") {
        Game game;
        Entity hero = Game::AddHero();
        CHECK(Game::RunFrame(0.0f) == "cu");

        hero.GetScript<Hero>()->OnEachStep = Note('s');
        Game::GetScene().After(0.25f, Note('a'));
        Game::GetScene().Every(0.125f, Note('b'), { .Times = 2 });
        CHECK(Game::RunFrame(0.25f) == "sbabu");
        CHECK(Game::RunFrame(0.25f) == "su");
    }

    TEST_CASE("What starts in a frame counts from the next one, whoever starts it") {
        Game game;
        Entity player = Game::AddHero();
        Game::RunFrame(0.0f);
        Hero* hero = player.GetScript<Hero>();
        hero->OnEachUpdate = [] {};

        bool hasStarted = false;
        const auto start = [&] {
            if (std::exchange(hasStarted, true))
                return;

            Game::GetScene().After(0.0f, Note('0'));
            Game::GetScene().After(0.25f, Note('a'));
            Game::GetScene().Every(0.25f, Note('b'), { .Times = 2, .StartsAtOnce = true });
        };

        float ts = 0.25f;
        SUBCASE("A step") { hero->OnEachStep = start; }
        SUBCASE("A step of a fast scene, in a frame that has none for the app") {
            Game::GetScene().ChangeSpeed(2.0f);
            hero->OnEachStep = start;
            ts = 0.125f;
        }
        SUBCASE("OnUpdate") { hero->OnEachUpdate = start; }
        SUBCASE("A timer") { Game::GetScene().After(0.0f, start); }
        SUBCASE("A press") {
            hero->OnJump = start;
            KeyPressedEvent pressed((int)KeyCode::Space, 0);
            Actions::OnEvent(pressed);
        }

        CHECK(Game::RunFrame(ts).empty());
        CHECK(hasStarted);
        CHECK(Game::RunFrame(ts) == "0bab");
        CHECK(Game::RunFrame(ts).empty());
    }

    TEST_CASE("A scene that is still built can start one, which doesn't count the frame that ends there, and one without a function is an error there too") {
        Game game;
        ErrorLog errors;
        s_BuildHouse = [](Scene& scene) {
            scene.After(1.0f, Note('a'));
            scene.After(1.0f, nullptr);
        };
        Scenes::Switch(Str::House);
        Game::RunFrame(0.0f);
        CHECK(errors.Errors.size() == 1);
        CHECK(Game::RunFrame(1.0f).empty());
        CHECK(Game::RunFrame(1.0f) == "a");
    }

    TEST_CASE("What a new scene starts with 0 seconds comes before its first OnUpdate, and nothing counts the frame before") {
        Game game;
        float shown = 0.0f;
        s_BuildHouse = [&](Scene& scene) {
            scene.After(0.3f, Note('x'));
            scene.After(0.0f, Note('0'));
            scene.After(0.0f, Note('1'), { .UsesAppTime = true });
            scene.Every(0.3f, Note('b'), { .StartsAtOnce = true });
            scene.Animate([&](float part) { shown = part; }, { .Seconds = 0.0f, .OnDone = Note('d') });
        };
        Scenes::Switch(Str::House);
        CHECK(Game::RunFrame(0.0f).empty());
        Game::AddHero();
        CHECK(Game::RunFrame(0.5f) == "c01bdu");
        CHECK(shown == 1.0f);
        CHECK(Game::RunFrame(0.3f) == "xbu");
    }

    TEST_CASE("An entity that one adds starts and updates in the same frame") {
        Game game;
        Game::GetScene().After(0.5f, [] { Game::AddHero(); });
        CHECK(Game::RunFrame(0.5f) == "cu");
    }

    TEST_CASE("They follow the speed of the scene, also if it changes while they wait") {
        Game game;
        Game::GetScene().After(1.0f, Note('s'));
        Game::GetScene().After(1.0f, Note('a'), { .UsesAppTime = true });
        CHECK(Game::RunFrame(0.5f).empty());

        TimeHandle slow = Game::GetScene().ChangeSpeed(0.5f);
        CHECK(Game::RunFrame(0.5f) == "a");
        CHECK(Game::RunFrame(0.25f).empty());
        slow.Stop();
        CHECK(Game::RunFrame(0.125f) == "s");
    }

    TEST_CASE("At speed 0 and in a pause they stand still, but for those with the app's time") {
        Game game;
        TimeHandle scenes = Game::GetScene().Every(1.0f, Note('s'));
        Game::GetScene().Every(1.0f, Note('a'), { .UsesAppTime = true });

        SUBCASE("Speed 0") { Game::GetScene().ChangeSpeed(0.0f); }
        SUBCASE("Paused") {
            AppStates::Push(CreateRef<PauseMenu>());
            Game::RunFrame(0.0f);
        }

        CHECK(Game::RunFrame(1.0f) == "a");
        CHECK(Game::RunFrame(2.0f) == "aa");
        CHECK(scenes.GetSecondsLeft() == 1.0f);
    }

    TEST_CASE("They end quietly with the scene") {
        Game game;
        TimeHandle ofScene = Game::GetScene().After(1.0f, Note('a'));
        TimeHandle ofApp = Game::GetScene().After(1.0f, Note('a'), { .UsesAppTime = true });
        Scenes::Switch(Str::House);
        Game::RunFrame(0.0f);
        CHECK(Scenes::GetCurrentName() == Str::House);
        CHECK_FALSE(ofScene.IsRunning());
        CHECK_FALSE(ofApp.IsRunning());
        CHECK(Game::RunFrame(5.0f).empty());
    }

    TEST_CASE("While the scene is left it is an error to start something, and once it was left all of it waits for the next OnPlay") {
        Game game;
        Scene& scene = Game::GetScene();
        Entity hero = Game::AddHero(), ship = scene.CreateEntity("Ship");
        const Ref<Dialogue> smith = CreateRef<Dialogue>();
        smith->SetCodeName("Smith");
        smith->AddPart("Start").Say("Hi");
        Game::RunFrame(0.0f);

        const auto startAll = [&] {
            return std::vector<bool> {
                scene.After(0.5f, Note('a')).IsRunning(), scene.Every(0.5f, Note('e'), { .Times = 1 }).IsRunning(), scene.Animate([](float) {}, { .Seconds = 0.5f, .OnDone = Note('v') }).IsRunning(),
                scene.StartSequence().Wait(0.5f).Do(Note('q')).IsRunning(), scene.StartDialogue(smith).IsRunning(), scene.MoveTo(ship, { 1.0f, 0.0f, 0.0f }, { .Speed = 1.0f }).IsRunning()
            };
        };

        std::vector<bool> whileLeft;
        const Listener hears = Events::Listen<Going>([&](const Going&) { whileLeft = startAll(); });
        hero.GetScript<Hero>()->OnEnd = [] { Events::Send(Going()); };
        {
            const ErrorLog log;
            scene.OnStop();
            CHECK(whileLeft == std::vector<bool>(6, false));
            REQUIRE(log.Errors.size() == 6);
            CHECK(log.Errors[0].find("After is called while the scene") != std::string::npos);
            CHECK(log.Errors[4].find("StartDialogue is called while the scene") != std::string::npos);
        }

        CHECK(startAll() == std::vector<bool>(6, true));
        hero.RemoveComponent<NativeScriptComponent>();
        scene.OnPlay();
        Game::RunFrame(0.0f);
        CHECK(Game::RunFrame(0.75f) == "aevq");
        CHECK(ship.GetComponent<TransformComponent>().Translation.X > 0.0f);
        Dialogues::Shutdown();
    }

    TEST_CASE("One whose function comes from a script isn't called when the script is gone") {
        Game game;
        Entity hero = Game::AddHero();
        Game::RunFrame(0.0f);

        TimeHandle again;
        hero.GetScript<Hero>()->OnEachUpdate = [&] {
            again = Game::GetScene().Every(1.0f, Note('a'));
            Game::GetScene().RemoveEntity(hero);
        };
        Game::GetScene().After(1.0f, Note('s'));
        Game::RunFrame(0.0f);
        CHECK(Game::RunFrame(1.0f) == "s");
        CHECK_FALSE(again.IsRunning());
    }

    TEST_CASE("One that two scripts own ends as soon as one of them is gone, and a warning says so once") {
        Game game;
        Entity hero = Game::AddHero(), guard = Game::AddHero();
        Game::RunFrame(0.0f);
        hero.GetScript<Hero>()->OnEachUpdate = [] {};
        TimeHandle shared;
        guard.GetScript<Hero>()->OnEachUpdate = [&] {
            if (!shared.IsRunning())
                shared = hero.GetScript<Hero>()->WaitInScene(60.0f);
        };
        Game::RunFrame(0.0f);
        CHECK(shared.IsRunning());

        guard.GetScript<Hero>()->OnEachUpdate = [] {};
        WarningLog warnings;
        Game::GetScene().RemoveEntity(guard);
        Game::RunFrame(0.0f);
        CHECK_FALSE(shared.IsRunning());
        Game::RunFrame(0.0f);
        CHECK(warnings.Warnings.size() == 1);
    }

    TEST_CASE("A script that is already removed can't give a function. When the whole scene is left, nobody is told") {
        Game game;
        Entity hero = Game::AddHero();
        Game::RunFrame(0.0f);
        hero.GetScript<Hero>()->OnEnd = [] {
            Game::GetScene().After(0.0f, Note('a'));
            Game::GetScene().Every(1.0f, Note('a'));
        };

        ErrorLog errors;
        SUBCASE("Removed") {
            Game::GetScene().RemoveEntity(hero);
            CHECK(errors.Errors.size() == 2);
        }
        SUBCASE("The scene is left") {
            Scenes::Switch(Str::House);
            Game::RunFrame(0.0f);
            CHECK(errors.Errors.empty());
        }

        CHECK(Game::RunFrame(2.0f).empty());
    }
}
