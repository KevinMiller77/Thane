#include <doctest/doctest.h>

#include <functional>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"
#include "yard.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );

    constexpr float s_Step = 0.25f;

    int s_Done = 0;
    std::function<void(Scene& scene)> s_BuildHouse;

    void CountDone() {
        s_Done++;
    }

    class Guard : public NativeScript {
    public:
        TimeHandle Walk(const Entity& entity, const Vec3f& goal) { return MoveTo(entity, goal, { .Speed = 4.0f, .OnDone = CountDone }); }
        TimeHandle Patrol(const Entity& entity) { return MoveAlong(entity, Path({ {}, { 4.0f, 0.0f, 0.0f } }), { .Speed = 4.0f, .OnDone = CountDone }); }
        TimeHandle Chase(const Entity& entity, const Entity& prey) { return Follow(entity, prey, { .Speed = 4.0f }); }

        std::function<void()> OnEachUpdate;

    protected:
        void OnUpdate(float ts) override {
            if (OnEachUpdate)
                OnEachUpdate();
        }

        void OnDestroy() override { Walk(GetEntity(), {}); }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() { MoveTo(GetEntity(), {}, { .Speed = 1.0f }); }
    };

    class Intro : public AppState {
    public:
        TimeHandle Walk(const Entity& entity, const Vec3f& goal) { return MoveTo(entity, goal, { .Speed = 4.0f, .OnDone = CountDone }); }
        TimeHandle Patrol(const Entity& entity) { return MoveAlong(entity, Path({ {}, { 4.0f, 0.0f, 0.0f } }), { .Speed = 4.0f, .OnDone = CountDone }); }
        TimeHandle Chase(const Entity& entity, const Entity& prey) { return Follow(entity, prey, { .Speed = 4.0f }); }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            s_BuildHouse = [](Scene& scene) {};
            Scenes::Use({ { Str::Town, [](Scene& scene) {} }, { Str::House, [](Scene& scene) { s_BuildHouse(scene); } } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            Run(0);
            s_Done = 0;
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void Run(int steps) { RunAppFrame(s_Step * (float)steps, s_Step, 20, [](float dt) {}); }

        static Entity Add(const char* name) { return Scenes::GetCurrent()->CreateEntity(name); }

        template<typename Script>
        static Entity AddWith(const char* name) {
            Entity entity = Add(name);
            entity.AddComponent<NativeScriptComponent>().Bind<Script>();
            Run(0);

            return entity;
        }
    };
}

TEST_SUITE("Moves of each owner") {
    TEST_CASE("Each of the three can be started by a script and by a state") {
        Game game;
        Entity keeper = Game::AddWith<Guard>("Keeper"), walker = Game::Add("Walker"), patrol = Game::Add("Patrol"), hound = Game::Add("Hound");
        const Ref<Intro> intro = CreateRef<Intro>();
        AppStates::Push(intro);
        Game::Run(0);

        SUBCASE("Script") {
            Guard& guard = *keeper.GetScript<Guard>();
            guard.Walk(walker, { 0.0f, 4.0f, 0.0f });
            guard.Patrol(patrol);
            guard.Chase(hound, patrol);
        }

        SUBCASE("State") {
            intro->Walk(walker, { 0.0f, 4.0f, 0.0f });
            intro->Patrol(patrol);
            intro->Chase(hound, patrol);
        }

        Game::Run(2);
        CHECK(IsNear(GetPlace(walker), { 0.0f, 2.0f, 0.0f }));
        CHECK(IsNear(GetPlace(patrol), { 2.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(hound), { 2.0f, 0.0f, 0.0f }));
        Game::Run(2);
        CHECK(s_Done == 2);
    }

    TEST_CASE("One of a script ends with the script, without OnDone, and who was moved stands still") {
        Game game;
        Entity keeper = Game::AddWith<Guard>("Keeper"), walker = Game::Add("Walker");
        walker.AddComponent<MoverComponent2D>();
        const TimeHandle walk = keeper.GetScript<Guard>()->Walk(walker, { 4.0f, 0.0f, 0.0f });
        Game::Run(1);
        CHECK(GetVelocity(walker) == Vec2f(4.0f, 0.0f));

        ErrorLog errors;
        keeper.RemoveComponent<NativeScriptComponent>();
        CHECK(errors.Errors.size() == 1);
        CHECK_FALSE(walk.IsRunning());
        Game::Run(4);
        CHECK(IsNear(GetPlace(walker), { 1.0f, 0.0f, 0.0f }));
        CHECK(GetVelocity(walker) == Vec2f());
        CHECK(s_Done == 0);
    }

    TEST_CASE("A script that is called starts its own, so it goes on when the caller is gone") {
        Game game;
        Entity keeper = Game::AddWith<Guard>("Keeper"), caller = Game::AddWith<Guard>("Caller"), walker = Game::Add("Walker");
        ErrorLog errors;
        caller.GetScript<Guard>()->OnEachUpdate = [&] {
            keeper.GetScript<Guard>()->Walk(walker, { 1.0f, 0.0f, 0.0f });
            Scenes::GetCurrent()->RemoveEntity(caller);
        };
        WarningLog warnings;
        Game::Run(0);
        CHECK_FALSE(caller.IsValid());
        Game::Run(1);
        CHECK(IsNear(GetPlace(walker), { 1.0f, 0.0f, 0.0f }));
        CHECK(s_Done == 1);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("One of a state goes at the speed of the scene, and ends when the state is popped") {
        Game game;
        Entity walker = Game::Add("Walker");
        const Ref<Intro> intro = CreateRef<Intro>();
        ErrorLog errors;
        CHECK_FALSE(intro->Walk(walker, { 4.0f, 0.0f, 0.0f }).IsRunning());
        CHECK(errors.Errors.size() == 1);

        AppStates::Push(intro);
        Game::Run(0);
        const TimeHandle walk = intro->Walk(walker, { 8.0f, 0.0f, 0.0f });
        Scenes::GetCurrent()->ChangeSpeed(0.5f);
        Game::Run(4);
        CHECK(IsNear(GetPlace(walker), { 2.0f, 0.0f, 0.0f }));

        AppStates::Pop(intro);
        Game::Run(0);
        CHECK_FALSE(walk.IsRunning());
        Game::Run(4);
        CHECK(IsNear(GetPlace(walker), { 2.0f, 0.0f, 0.0f }));
        CHECK(s_Done == 0);
    }

    TEST_CASE("One of a state ends with the scene of what it moves, and the state goes on") {
        Game game;
        const Ref<Intro> intro = CreateRef<Intro>();
        AppStates::Push(intro);
        Game::Run(0);
        TimeHandle walk = intro->Walk(Game::Add("Walker"), { 8.0f, 0.0f, 0.0f });
        Scenes::Switch(Str::House);
        Game::Run(1);
        CHECK_FALSE(walk.IsRunning());
        walk.Finish();
        Game::Run(2);
        CHECK(s_Done == 0);
    }

    TEST_CASE("With 0 seconds, what a new scene moves is there after its first step, and as the first step of a sequence after the second") {
        Game game;
        Entity gate, lamp;
        s_BuildHouse = [&](Scene& scene) {
            gate = scene.CreateEntity("Gate");
            lamp = scene.CreateEntity("Lamp");
            scene.MoveTo(gate, { 1.0f, 0.0f, 0.0f }, { .Seconds = 0.0f });
            scene.StartSequence().MoveTo(lamp, { 2.0f, 0.0f, 0.0f }, { .Seconds = 0.0f });
        };
        Scenes::Switch(Str::House);
        Game::Run(0);

        Game::Run(1);
        CHECK(IsNear(GetPlace(gate), { 1.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(lamp), {}));
        Game::Run(1);
        CHECK(IsNear(GetPlace(lamp), { 2.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("Whoever starts the last one takes over, also from another owner") {
        Game game;
        Entity keeper = Game::AddWith<Guard>("Keeper"), walker = Game::Add("Walker");
        const TimeHandle first = Scenes::GetCurrent()->MoveTo(walker, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = CountDone });
        const TimeHandle second = keeper.GetScript<Guard>()->Walk(walker, { 0.0f, 1.0f, 0.0f });
        CHECK_FALSE(first.IsRunning());
        Game::Run(1);
        CHECK(IsNear(GetPlace(walker), { 0.0f, 1.0f, 0.0f }));
        CHECK_FALSE(second.IsRunning());
        CHECK(s_Done == 1);
    }

    TEST_CASE("In a constructor it is an error, and nothing moves") {
        Game game;
        ErrorLog errors;
        Game::AddWith<TooEarly>("Early");
        CHECK(errors.Errors.size() == 1);
    }
}
