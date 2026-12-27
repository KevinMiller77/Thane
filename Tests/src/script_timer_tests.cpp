#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );
    Str( Door  );
    Str( Guard );

    std::string s_Heard;

    std::function<void()> Note(char letter) {
        return [letter] { s_Heard += letter; };
    }

    class Door : public NativeScript {
    public:
        TimeHandle Wait(float seconds, const std::function<void()>& function, const AfterOptions& options = {}) { return After(seconds, function, options); }
        TimeHandle Repeat(float seconds, const std::function<void()>& function, const EveryOptions& options = {}) { return Every(seconds, function, options); }
        void Sleep() { StopUpdates(); }

        std::function<void()> OnEachUpdate;

    protected:
        void OnUpdate(float ts) override {
            if (OnEachUpdate)
                OnEachUpdate();
        }
    };

    class Alarm : public NativeScript {
    protected:
        void OnCreate() override { After(1.0f, Note('a')); }
        void OnDestroy() override {
            After(0.0f, Note('d'));
            Every(1.0f, Note('d'));
        }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() {
            After(0.0f, Note('e'));
            Every(1.0f, Note('e'));
        }
    };

    template<typename Script>
    Entity Add(const std::string& name) {
        Entity entity = Scenes::GetCurrent()->CreateEntity(name);
        entity.AddComponent<NativeScriptComponent>().Bind<Script>();

        return entity;
    }

    std::string RunFrame(float ts) {
        s_Heard.clear();
        RunAppFrame(ts, 0.25f, 10, [](float dt) {});

        return s_Heard;
    }

    struct Game {
        Game() {
            ComponentTypes::RegisterEngineTypes();
            ScriptTypes::Register<Alarm>("Alarm");
            Storage::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene& scene) {} }, { Str::House, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() {
            Scenes::Shutdown();
            Storage::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }
    };
}

TEST_SUITE("Script timers") {
    TEST_CASE("They follow the scene's time, or the app's, and end with the script") {
        Game game;
        Entity door = Add<Door>(Str::Door);
        RunFrame(0.0f);
        Scenes::GetCurrent()->ChangeSpeed(0.5f);
        TimeHandle wait = door.GetScript<Door>()->Wait(1.0f, Note('s'));
        door.GetScript<Door>()->Wait(1.0f, Note('a'), { .UsesAppTime = true });
        TimeHandle repeat = door.GetScript<Door>()->Repeat(1.0f, Note('r'), { .UsesAppTime = true });
        CHECK(RunFrame(1.0f) == "ar");
        CHECK(wait.GetProgress() == 0.5f);

        door.RemoveComponent<NativeScriptComponent>();
        CHECK_FALSE(wait.IsRunning());
        CHECK_FALSE(repeat.IsRunning());
        CHECK(RunFrame(5.0f).empty());
    }

    TEST_CASE("What starts in OnCreate counts from the next frame, so it isn't a frame too short") {
        Game game;
        Add<Alarm>("Bell");
        CHECK(RunFrame(1.0f).empty());
        CHECK(RunFrame(1.0f) == "a");
    }

    TEST_CASE("They are still called while the script sleeps") {
        Game game;
        Entity door = Add<Door>(Str::Door);
        RunFrame(0.0f);
        door.GetScript<Door>()->Repeat(1.0f, Note('r'));
        door.GetScript<Door>()->Sleep();
        CHECK(RunFrame(2.0f) == "rr");
    }

    TEST_CASE("One can remove its own entity, and the rest of the function runs") {
        Game game;
        Entity door = Add<Door>(Str::Door);
        RunFrame(0.0f);
        Door* script = door.GetScript<Door>();
        std::string name = "still here";
        script->Repeat(1.0f, [=] {
            Scenes::GetCurrent()->RemoveEntity(door);
            CHECK(script->GetScene() == Scenes::GetCurrent());
            s_Heard += name;
        });
        script->Wait(2.0f, Note('w'));
        CHECK(RunFrame(5.0f) == "still here");
        CHECK_FALSE(door.IsValid());
    }

    TEST_CASE("A script that is called starts its own, so they go on when the caller is gone") {
        Game game;
        Entity door = Add<Door>(Str::Door), guard = Add<Door>(Str::Guard);
        RunFrame(0.0f);

        TimeHandle close;
        guard.GetScript<Door>()->OnEachUpdate = [&] {
            close = door.GetScript<Door>()->Wait(1.0f, Note('c'));
            Scenes::GetCurrent()->RemoveEntity(guard);
        };
        WarningLog warnings;
        RunFrame(0.0f);
        CHECK_FALSE(guard.IsValid());
        CHECK(RunFrame(1.0f) == "c");
        CHECK(warnings.Warnings.empty());

        guard = Add<Door>(Str::Guard);
        RunFrame(0.0f);
        guard.GetScript<Door>()->OnEachUpdate = [&] {
            close = door.GetScript<Door>()->Wait(1.0f, Note('c'));
            Scenes::GetCurrent()->RemoveEntity(door);
        };
        RunFrame(0.0f);
        CHECK_FALSE(close.IsRunning());
        Scenes::GetCurrent()->RemoveEntity(guard);
    }

    TEST_CASE("In a constructor there is no scene yet, so that is an error") {
        Game game;
        ErrorLog errors;
        Add<TooEarly>("Clock");
        CHECK(RunFrame(2.0f).empty());
        REQUIRE(errors.Errors.size() == 2);
        CHECK(errors.Errors[0].find("TooEarly calls After in its constructor") != std::string::npos);
        CHECK(errors.Errors[1].find("TooEarly calls Every in its constructor") != std::string::npos);
        CHECK(errors.Errors[1].find("OnCreate") != std::string::npos);
    }

    TEST_CASE("In OnDestroy it is an error, but not when the whole scene is left") {
        Game game;
        Entity alarm = Add<Alarm>("Bell");
        RunFrame(0.0f);

        ErrorLog errors;
        SUBCASE("Removed") {
            Scenes::GetCurrent()->RemoveEntity(alarm);
            REQUIRE(errors.Errors.size() == 2);
            CHECK(errors.Errors[0].find("Alarm on Bell calls After when it is already removed") != std::string::npos);
        }
        SUBCASE("The scene is left") {
            Scenes::Switch(Str::House);
            RunFrame(0.0f);
            CHECK(errors.Errors.empty());
        }

        CHECK(RunFrame(2.0f).empty());
    }

    TEST_CASE("An entity that goes along to the next scene starts them anew") {
        Game game;
        Add<Alarm>("Hero").AddComponent<PersistentComponent>("Hero", Reach::EveryScene);
        RunFrame(0.0f);
        RunFrame(0.75f);

        Scenes::Switch(Str::House);
        CHECK(RunFrame(0.0f).empty());
        REQUIRE(Scenes::GetCurrent()->FindPersistent("Hero"));
        CHECK(RunFrame(5.0f).empty());
        CHECK(RunFrame(0.75f).empty());
        CHECK(RunFrame(0.25f) == "a");
    }

    TEST_CASE("More than 1000 that are running in one script are one warning, and those that are over don't count") {
        Game game;
        Entity door = Add<Door>(Str::Door), guard = Add<Door>(Str::Guard);
        RunFrame(0.0f);
        WarningLog warnings;
        for (int i = 0; i < 900; i++) {
            door.GetScript<Door>()->Wait(0.0f, [] {});
            guard.GetScript<Door>()->Repeat(1.0f, [] {});
        }

        RunFrame(0.0f);
        for (int i = 0; i < 1000; i++)
            door.GetScript<Door>()->Repeat(1.0f, [] {});
        CHECK(warnings.Warnings.empty());

        door.GetScript<Door>()->Repeat(1.0f, [] {});
        CHECK(warnings.Warnings.size() == 1);

        for (int i = 0; i < 2000; i++)
            door.GetScript<Door>()->Repeat(1.0f, [] {});
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Door on Door has more than 1000 timers") != std::string::npos);
    }
}
