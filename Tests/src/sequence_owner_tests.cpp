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

    std::string s_Heard;
    std::function<void(Scene& scene)> s_BuildHouse;

    std::function<void()> Note(char letter) {
        return [letter] { s_Heard += letter; };
    }

    struct GateOpened { int Gate = 0; };
    struct DoorOpened {};

    class Guide : public NativeScript {
    public:
        Sequence Start(const SequenceOptions& options = {}) { return StartSequence(options); }
        void Tell() { StartSequence().Do(Note('a')).Wait(1.0f).Do(Note('b')); }
        void AddTo(Sequence& tour) { tour.Do(Note('v')); }

        std::function<void()> OnEachUpdate, OnEnd;

    protected:
        void OnUpdate(float ts) override { Run(OnEachUpdate); }
        void OnDestroy() override { Run(OnEnd); }

    private:
        static void Run(const std::function<void()>& function) {
            if (function)
                function();
        }
    };

    class Curtain : public NativeScript {
    public:
        static constexpr float Open = 1.0f, Closed = 0.0f;

        float Height = Open;
        std::string SeenInUpdates;

    protected:
        void OnCreate() override {
            StartSequence().Do([this] { Height = Closed; }).Wait(0.3f).Do([this] { Height = Open; });
            StartSequence().UntilEvent<DoorOpened>().Do(Note('d'));
        }

        void OnUpdate(float ts) override {
            SeenInUpdates += Height == Open ? 'o' : 'c';
            if (SeenInUpdates.size() == 1)
                Events::Send(DoorOpened());
        }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() { StartSequence().Do(Note('x')).Wait(1.0f); }
    };

    std::function<void()> s_DoInConstructor;

    class EarlyVisitor : public NativeScript {
    public:
        EarlyVisitor() { s_DoInConstructor(); }
    };

    class Menu : public AppState {
    public:
        Sequence Start() { return StartSequence(); }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            s_BuildHouse = [](Scene& scene) {};
            Scenes::Use({ { Str::Town, [](Scene& scene) {} }, { Str::House, [](Scene& scene) { s_BuildHouse(scene); } } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static std::string RunFrame(float ts) {
            s_Heard.clear();
            RunAppFrame(ts, 0.25f, 20, [](float dt) {});

            return s_Heard;
        }

        template<typename Script>
        static Entity Add(const char* name) {
            Entity entity = Scenes::GetCurrent()->CreateEntity(name);
            entity.AddComponent<NativeScriptComponent>().Bind<Script>();
            RunFrame(0.0f);

            return entity;
        }
    };
}

TEST_SUITE("Sequence of each owner") {
    TEST_CASE("That of a script follows the scene's time and stops when the script goes") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide");
        Scenes::GetCurrent()->ChangeSpeed(0.5f);
        const Sequence intro = guide.GetScript<Guide>()->Start().Wait(1.0f).Do(Note('a')).Wait(1.0f).Do(Note('b'));
        CHECK(Game::RunFrame(1.0f).empty());
        CHECK(Game::RunFrame(1.0f) == "a");

        WarningLog warnings;
        guide.RemoveComponent<NativeScriptComponent>();
        CHECK_FALSE(intro.IsRunning());
        CHECK(Game::RunFrame(5.0f).empty());
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("A script that is called starts its own, so it goes on when the caller is gone") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide"), caller = Game::Add<Guide>("Caller");
        caller.GetScript<Guide>()->OnEachUpdate = [&] {
            guide.GetScript<Guide>()->Tell();
            Scenes::GetCurrent()->RemoveEntity(caller);
        };
        WarningLog warnings;
        Game::RunFrame(0.0f);
        CHECK_FALSE(caller.IsValid());
        CHECK(Game::RunFrame(1.0f) == "ab");
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("What another script adds to that of a script belongs to both, so nothing of it is called when either is gone") {
        const std::function<void(Sequence&)> addDo = [](Sequence& tour) { tour.Do(Note('b')); };
        const std::function<void(Sequence&)> addOnDone = [](Sequence& tour) { tour.Animate([](float) {}, { .Seconds = 0.5f, .OnDone = Note('b') }); };
        enum class Gone { Nobody, Visitor, Guide };
        for (const auto& add : { addDo, addOnDone }) {
            for (Gone gone : { Gone::Nobody, Gone::Visitor, Gone::Guide }) {
                CAPTURE(gone);
                Game game;
                Entity guide = Game::Add<Guide>("Guide"), visitor = Game::Add<Guide>("Visitor");
                Sequence tour = guide.GetScript<Guide>()->Start().Do(Note('a')).Wait(1.0f);
                bool hasAdded = false;
                visitor.GetScript<Guide>()->OnEachUpdate = [&] {
                    if (!std::exchange(hasAdded, true))
                        add(tour);
                };
                CHECK(Game::RunFrame(0.0f) == "a");

                WarningLog warnings;
                if (gone != Gone::Nobody)
                    Scenes::GetCurrent()->RemoveEntity(gone == Gone::Visitor ? visitor : guide);
                CHECK(Game::RunFrame(2.0f) == (gone == Gone::Nobody ? "b" : ""));
                CHECK_FALSE(tour.IsRunning());
                CHECK(warnings.Warnings.size() == (gone == Gone::Visitor ? 1 : 0));
            }
        }
    }

    TEST_CASE("What a function of both adds belongs to both too, and so does what a script adds when the guide calls it") {
        for (bool isCalledByGuide : { false, true }) {
            for (bool isVisitorGone : { false, true }) {
                CAPTURE(isCalledByGuide);
                CAPTURE(isVisitorGone);
                Game game;
                Entity guide = Game::Add<Guide>("Guide"), visitor = Game::Add<Guide>("Visitor");
                Sequence tour = guide.GetScript<Guide>()->Start().Wait(1.0f);
                const std::function<void()> round = [&] {
                    s_Heard += 'r';
                    tour.Wait(1.0f).Do([&] { round(); });
                };
                bool hasAdded = false;
                (isCalledByGuide ? guide : visitor).GetScript<Guide>()->OnEachUpdate = [&] {
                    if (std::exchange(hasAdded, true))
                        return;

                    if (isCalledByGuide)
                        visitor.GetScript<Guide>()->AddTo(tour.Wait(1.0f));
                    else
                        tour.Do([&] { round(); });
                };
                Game::RunFrame(0.0f);
                CHECK(Game::RunFrame(1.0f) == (isCalledByGuide ? "" : "r"));

                WarningLog warnings;
                if (isVisitorGone)
                    Scenes::GetCurrent()->RemoveEntity(visitor);
                CHECK(Game::RunFrame(1.0f) == (isVisitorGone ? "" : isCalledByGuide ? "v" : "r"));
                CHECK(warnings.Warnings.size() == (isVisitorGone ? 1 : 0));
            }
        }
    }

    TEST_CASE("In its constructor a script can't add a function to another one's, but it can call one that starts its own") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide");
        Sequence ofScript = guide.GetScript<Guide>()->Start().Wait(1.0f), ofScene = Scenes::GetCurrent()->StartSequence().Wait(1.0f);
        ErrorLog errors;
        std::string expected;
        size_t errorCount = 1;
        SUBCASE("A Do for that of a script") {
            s_DoInConstructor = [&] { ofScript.Do(Note('x')); };
        }
        SUBCASE("A Do for that of a scene") {
            s_DoInConstructor = [&] { ofScene.Do(Note('x')); };
        }
        SUBCASE("An OnDone") {
            s_DoInConstructor = [&] { ofScript.Animate([](float) {}, { .Seconds = 0.5f, .OnDone = Note('x') }); };
        }
        SUBCASE("An OnDone without another function, which is told twice") {
            s_DoInConstructor = [&] { ofScript.AnimateValue(guide, &TransformComponent::Scale, 2.0f, { .Seconds = 0.5f, .OnDone = Note('x') }); };
            errorCount = 2;
        }
        SUBCASE("The guide starts its own") {
            s_DoInConstructor = [&] { guide.GetScript<Guide>()->Tell(); };
            expected = "ab";
            errorCount = 0;
        }

        Game::Add<EarlyVisitor>("Visitor");
        REQUIRE(errors.Errors.size() == errorCount);
        if (errorCount > 0)
            CHECK(errors.Errors[0].find("EarlyVisitor gives a function in its constructor") != std::string::npos);
        std::string heard = Game::RunFrame(0.5f);
        heard += Game::RunFrame(2.0f);
        CHECK(heard == expected);
        CHECK_FALSE(ofScript.IsRunning());
    }

    TEST_CASE("That of a scene ends with a warning when the script that gave a function is gone") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide");
        Sequence intro = Scenes::GetCurrent()->StartSequence().Do(Note('a')).Wait(1.0f);
        guide.GetScript<Guide>()->OnEachUpdate = [&] {
            intro.Do(Note('b'));
            Scenes::GetCurrent()->RemoveEntity(guide);
        };
        CHECK(Game::RunFrame(0.0f) == "a");
        intro.Do(Note('c'));

        WarningLog warnings;
        SUBCASE("In an update") { CHECK(Game::RunFrame(1.0f).empty()); }
        SUBCASE("Finished") {
            s_Heard.clear();
            intro.Finish();
            CHECK(s_Heard.empty());
        }

        CHECK_FALSE(intro.IsRunning());
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("ends at step 3 of 4, Do") != std::string::npos);
    }

    TEST_CASE("That of a scene ends with a warning too when it is the script of an OnDone that is gone") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide"), lamp = Scenes::GetCurrent()->CreateEntity("Lamp");
        Sequence intro = Scenes::GetCurrent()->StartSequence().Wait(0.5f);
        std::function<void()> add;
        SUBCASE("Of an AnimateValue") {
            add = [&] { intro.AnimateValue(lamp, &TransformComponent::Scale, 2.0f, { .Seconds = 1.0f, .OnDone = Note('b') }); };
        }
        SUBCASE("Of an Animate") {
            add = [&] { intro.Animate([](float) {}, { .Seconds = 1.0f, .OnDone = Note('b') }); };
        }

        guide.GetScript<Guide>()->OnEachUpdate = [&] {
            add();
            Scenes::GetCurrent()->RemoveEntity(guide);
        };
        Game::RunFrame(0.0f);
        intro.Do(Note('c'));

        WarningLog warnings;
        CHECK(Game::RunFrame(2.0f).empty());
        CHECK_FALSE(intro.IsRunning());
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("ends at step 2 of 3") != std::string::npos);
    }

    TEST_CASE("That of a scene ends with the scene, and that of a state when it is popped") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>();
        AppStates::Push(menu);
        Game::RunFrame(0.0f);
        const Sequence ofScene = Scenes::GetCurrent()->StartSequence().Wait(1.0f).Do(Note('s'));
        const Sequence ofState = menu->Start().Wait(1.0f).Do(Note('m')).Wait(1.0f).Do(Note('n'));

        Scenes::Switch(Str::House);
        Game::RunFrame(0.0f);
        CHECK_FALSE(ofScene.IsRunning());
        CHECK(Game::RunFrame(1.0f) == "m");

        AppStates::Pop(menu);
        Game::RunFrame(0.0f);
        CHECK_FALSE(ofState.IsRunning());
        CHECK(Game::RunFrame(5.0f).empty());
    }

    TEST_CASE("After a scene switch the first steps come before the first update, and an event that is sent there is heard") {
        Game game;
        Entity curtain;
        s_BuildHouse = [&](Scene& scene) {
            curtain = scene.CreateEntity("Curtain");
            curtain.AddComponent<NativeScriptComponent>().Bind<Curtain>();
        };
        Scenes::Switch(Str::House);
        Game::RunFrame(0.0f);

        CHECK(Game::RunFrame(0.5f).empty());
        CHECK(curtain.GetScript<Curtain>()->SeenInUpdates == "c");
        CHECK(Game::RunFrame(0.25f) == "d");
        CHECK(curtain.GetScript<Curtain>()->SeenInUpdates == "cc");
        Game::RunFrame(0.25f);
        CHECK(curtain.GetScript<Curtain>()->SeenInUpdates == "cco");
    }

    TEST_CASE("What a script adds to the sequence of a state belongs to the state, so it comes when the script is gone") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>();
        AppStates::Push(menu);
        Entity guide = Game::Add<Guide>("Guide");
        Sequence credits = menu->Start().Wait(1.0f);
        guide.GetScript<Guide>()->OnEachUpdate = [&] {
            credits.Do(Note('a'));
            Scenes::GetCurrent()->RemoveEntity(guide);
        };

        WarningLog warnings;
        CHECK(Game::RunFrame(0.0f).empty());
        CHECK_FALSE(guide.IsValid());
        CHECK(Game::RunFrame(1.0f) == "a");
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("In a second round, one in a Together whose script is gone ends the sequence too") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide");
        Sequence rounds = Scenes::GetCurrent()->StartSequence().Wait(1.0f);
        bool hasAdded = false;
        guide.GetScript<Guide>()->OnEachUpdate = [&] {
            if (!std::exchange(hasAdded, true))
                rounds.Together([](Sequence& all) { all.Do(Note('a')); }).Repeat(Forever);
        };
        Game::RunFrame(0.0f);
        CHECK(Game::RunFrame(1.5f) == "a");

        Scenes::GetCurrent()->RemoveEntity(guide);
        WarningLog warnings;
        CHECK(Game::RunFrame(1.0f).empty());
        CHECK_FALSE(rounds.IsRunning());
        CHECK(warnings.Warnings.size() == 1);
    }

    TEST_CASE("In a constructor, in OnDestroy and before the state is on it is one error, however many steps it has") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide");
        ErrorLog errors;
        SUBCASE("Constructor") { Game::Add<TooEarly>("Early"); }
        SUBCASE("State") { CreateRef<Menu>()->Start().Do(Note('x')); }
        SUBCASE("OnDestroy") {
            guide.GetScript<Guide>()->OnEnd = [&] { guide.GetScript<Guide>()->Tell(); };
            Scenes::GetCurrent()->RemoveEntity(guide);
        }

        CHECK(errors.Errors.size() == 1);
        CHECK(Game::RunFrame(2.0f).empty());
    }

    TEST_CASE("In OnDestroy it is no error when the whole scene is left, because nobody would see it") {
        Game game;
        Entity guide = Game::Add<Guide>("Guide");
        guide.GetScript<Guide>()->OnEnd = [&] {
            guide.GetScript<Guide>()->Tell();
            Scenes::GetCurrent()->StartSequence().Do(Note('x'));
        };

        ErrorLog errors;
        Scenes::Switch(Str::House);
        Game::RunFrame(0.0f);
        CHECK(errors.Errors.empty());
        CHECK(Game::RunFrame(2.0f).empty());
    }

    TEST_CASE("UntilEvent goes on when the event is heard, but not for one before its step") {
        Game game;
        Scenes::GetCurrent()->StartSequence().Wait(1.0f).UntilEvent<GateOpened>().Do(Note('a')).UntilEvent<GateOpened>().Do(Note('b'));
        Events::Send(GateOpened());
        CHECK(Game::RunFrame(1.0f).empty());
        CHECK(Game::RunFrame(1.0f).empty());

        Events::Send(DoorOpened());
        CHECK(Game::RunFrame(1.0f).empty());
        Events::Send(GateOpened());
        CHECK(Game::RunFrame(1.0f) == "a");
        CHECK(Game::RunFrame(1.0f).empty());
        Events::Send(GateOpened());
        CHECK(Game::RunFrame(1.0f) == "b");
    }

    TEST_CASE("Finished, UntilEvent isn't waited for") {
        Game game;
        Sequence intro = Scenes::GetCurrent()->StartSequence().UntilEvent<GateOpened>().Do(Note('a'));
        Game::RunFrame(0.0f);
        intro.Finish();
        CHECK(s_Heard == "a");
        Events::Send(GateOpened());
        CHECK(Game::RunFrame(1.0f).empty());
    }
}
