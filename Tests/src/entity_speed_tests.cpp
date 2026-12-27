#include <doctest/doctest.h>

#include <functional>
#include <limits>
#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Core/AppSteps.h>
#include <Scene/ComponentTypes.h>

#include "app_frame.h"
#include "error_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( Run   );
    Str( Speed );

    constexpr float s_Step = 0.25f;
    constexpr uint32 s_MaxSteps = 5;

    struct Honk {};

    struct Farewell {
        ~Farewell() { OnGone(); }

        std::function<void()> OnGone;
    };

    class Clock : public NativeScript {
    public:
        TimeHandle Call(float seconds, const AfterOptions& options = {}) { return After(seconds, [this] { Calls++; }, options); }
        TimeHandle Slide(const Entity& entity) { return AnimateValue(entity, &TransformComponent::Translation, { 8.0f, 0.0f, 0.0f }, { .Seconds = s_Step * 8.0f }); }

        std::function<void()> OnEachUpdate;

        float Seconds = 0.0f;
        float StepSeconds = 0.0f;
        int Updates = 0;
        int Steps = 0;
        int Calls = 0;
        int Honks = 0;
        int Notifies = 0;
        int Contacts = 0;

    protected:
        void OnCreate() override {
            Listen<Honk>([this] { Honks++; });
        }

        void OnUpdate(float ts) override {
            Seconds += ts;
            Updates++;
            if (OnEachUpdate)
                OnEachUpdate();
        }

        void OnFixedUpdate(float dt) override {
            StepSeconds += dt;
            Steps++;
        }

        void OnNotify(const std::string& name) override { Notifies++; }
        void OnContactBegin(const Contact2D& contact) override { Contacts++; }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Scenes::Use({ { Str::Town, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            Run(1, 0.0f);
        }

        ~Game() {
            Scenes::Shutdown();
            AppSteps::Reset();
        }

        static void Run(int frames, float seconds = s_Step) {
            for (int i = 0; i < frames; i++)
                RunAppFrame(seconds, s_Step, s_MaxSteps, [](float dt) {});
        }

        static Scene& GetScene() { return *Scenes::GetCurrent(); }

        static Entity Add(const Vec3f& place = {}) {
            Entity entity = GetScene().CreateEntity("Clock");
            entity.GetComponent<TransformComponent>().Translation = place;
            entity.AddComponent<NativeScriptComponent>().Bind<Clock>();

            return entity;
        }

        static Entity AddMover(const Vec3f& place, const Vec2f& velocity) {
            Entity entity = Add(place);
            entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Body });
            entity.AddComponent<MoverComponent2D>().Velocity = velocity;

            return entity;
        }

        static float GetX(Entity entity) { return entity.GetWorldTransform().Translation.X; }
    };

    Ref<AnimStateMachine> CreateRunning() {
        const Ref<Texture2D> nothingToDraw;
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        for (int i = 0; i < 4; i++)
            flipbook->AddFrame(nothingToDraw);

        Ref<AnimSequence> run = CreateRef<AnimSequence>();
        run->SetFlipbook(flipbook);
        run->SetFramesPerSecond(1.0f / s_Step);
        run->AddNotify(1, Str::Run);

        Ref<AnimSet> set = CreateRef<AnimSet>();
        set->AddSequence(Str::Run, run);
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(set);
        machine->AddState(Str::Run, Str::Run);

        return machine;
    }
}

TEST_SUITE("Speed of one thing") {
    TEST_CASE("Scripts, movers, animations and timers of the entity get less time, and those of others don't") {
        Game game;
        for (bool isSlow : { true, false }) {
            Entity entity = Game::AddMover({ 0.0f, isSlow ? 0.0f : 9.0f, 0.0f }, { 1.0f / s_Step, 0.0f });
            entity.AddComponent<SpriteRendererComponent>();
            entity.AddComponent<SpriteAnimatorComponent>(CreateRunning());
            if (isSlow)
                entity.AddComponent<SpeedComponent>(0.5f);

            Game::Run(1, 0.0f);
            const auto clock = entity.GetScript<Clock>();
            clock->Call(s_Step * 2.0f);
            clock->Call(s_Step * 2.0f, { .UsesAppTime = true });
            Game::Run(1);
            CHECK(clock->Seconds == s_Step * (isSlow ? 0.5f : 1.0f));
            CHECK(clock->StepSeconds == clock->Seconds);
            CHECK(clock->Steps == 1);
            CHECK(Game::GetX(entity) == doctest::Approx(isSlow ? 0.5f : 1.0f));
            CHECK(clock->Notifies == (isSlow ? 0 : 1));

            Game::Run(2);
            CHECK(clock->Calls == (isSlow ? 1 : 2));
            CHECK(clock->Notifies == 1);
            Game::Run(1);
            CHECK(clock->Calls == 2);
        }
    }

    TEST_CASE("It is multiplied with the speed of a parent and of the scene") {
        Game game;
        Entity parent = Game::Add(), child = Game::Add();
        child.SetParent(parent);
        parent.AddComponent<SpeedComponent>(0.5f);
        child.AddComponent<SpeedComponent>(0.5f);
        Entity grandchild = Game::Add();
        grandchild.SetParent(child);
        Game::GetScene().ChangeSpeed(0.5f);
        Game::Run(4);
        CHECK(parent.GetScript<Clock>()->Seconds == s_Step);
        CHECK(child.GetScript<Clock>()->Seconds == s_Step * 0.5f);
        CHECK(grandchild.GetScript<Clock>()->Seconds == s_Step * 0.5f);
        CHECK(child.GetScript<Clock>()->Steps == 2);
        CHECK(child.GetScript<Clock>()->StepSeconds == s_Step * 0.5f);
    }

    TEST_CASE("At 0 it stands still without updates, but hears events, and others bump into it") {
        Game game;
        Entity statue = Game::AddMover({}, { 4.0f, 0.0f }), walker = Game::AddMover({ -3.0f, 0.0f, 0.0f }, { 4.0f, 0.0f });
        statue.AddComponent<SpeedComponent>(0.0f);
        Game::Run(1, 0.0f);
        const auto clock = statue.GetScript<Clock>();
        const TimeHandle call = clock->Call(s_Step);
        Game::Run(8);
        CHECK(clock->Updates == 0);
        CHECK(clock->Steps == 0);
        CHECK(clock->Calls == 0);
        CHECK(call.GetSecondsLeft() == s_Step);
        CHECK(Game::GetX(statue) == 0.0f);

        CHECK(clock->Contacts == 1);
        CHECK(Game::GetX(walker) == doctest::Approx(-1.0f).epsilon(0.02));
        Events::Send(Honk {});
        CHECK(clock->Honks == 1);
    }

    TEST_CASE("It counts from the next frame, and what is left of a timer or an animation takes longer") {
        Game game;
        Entity entity = Game::Add(), lift = Game::GetScene().CreateEntity();
        Game::Run(1, 0.0f);
        const auto clock = entity.GetScript<Clock>();
        clock->Call(s_Step * 2.0f);
        const TimeHandle slide = clock->Slide(lift);
        clock->OnEachUpdate = [&] {
            clock->OnEachUpdate = nullptr;
            entity.AddComponent<SpeedComponent>(0.5f);
        };
        Game::Run(1);
        CHECK(clock->Seconds == s_Step);
        CHECK(Game::GetX(lift) == doctest::Approx(1.0f));

        Game::Run(1);
        CHECK(clock->Seconds == s_Step * 1.5f);
        CHECK(clock->Calls == 0);
        CHECK(Game::GetX(lift) == doctest::Approx(1.5f));
        Game::Run(1);
        CHECK(clock->Calls == 1);
        CHECK(slide.GetSecondsLeft() == doctest::Approx(s_Step * 6.0f));

        entity.RemoveComponent<SpeedComponent>();
        Game::Run(1);
        CHECK(Game::GetX(lift) == doctest::Approx(3.0f));
    }

    TEST_CASE("What the scene starts doesn't follow the speed of an entity") {
        Game game;
        Entity slow = Game::Add();
        slow.AddComponent<SpeedComponent>(0.0f);
        int calls = 0;
        Game::GetScene().After(s_Step, [&] { calls++; });
        Game::GetScene().AnimateValue(slow, &TransformComponent::Translation, { 1.0f, 0.0f, 0.0f }, { .Seconds = s_Step });
        Game::Run(2);
        CHECK(calls == 1);
        CHECK(Game::GetX(slow) == 1.0f);
    }

    TEST_CASE("The shake of a camera follows the speed of the camera") {
        Game game;
        Entity camera = Game::GetScene().CreateEntity();
        CameraShake& shake = camera.AddComponent<CameraComponent>().Shake;
        camera.AddComponent<SpeedComponent>(0.5f);
        CameraShake expected;
        shake.Start(1.0f, 10.0f, 3.0f);
        expected.Start(1.0f, 10.0f, 3.0f);

        Game::Run(1);
        expected.Update(s_Step * 0.5f);
        CHECK(shake.GetOffset() == expected.GetOffset());
    }

    TEST_CASE("It is saved") {
        Game game;
        ComponentTypes::RegisterEngineTypes();
        Entity saved = Game::GetScene().CreateEntity(), loaded = Game::GetScene().CreateEntity();
        saved.AddComponent<SpeedComponent>(0.25f);
        loaded.AddComponent<SpeedComponent>();
        CHECK(loaded.GetComponent<SpeedComponent>().Speed == 1.0f);

        YAML::Node data;
        const ComponentType* type = ComponentTypes::Find(Str::Speed);
        REQUIRE(type);
        type->Save(saved, data);
        type->Load(loaded, data);
        CHECK(loaded.GetComponent<SpeedComponent>().Speed == 0.25f);
    }

    TEST_CASE("Below 0 it stands still, and what isn't a number is the usual speed, with one error") {
        for (float wrong : { -1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() }) {
            Game game;
            ErrorLog errors;
            Entity entity = Game::Add();
            entity.AddComponent<SpeedComponent>(wrong);
            Game::Run(3);
            CHECK(entity.GetScript<Clock>()->Seconds == (wrong < 0.0f ? 0.0f : s_Step * 3.0f));
            REQUIRE(errors.Errors.size() == 1);
            CHECK(errors.Errors[0].find(wrong < 0.0f ? "Clock can't have the speed -1.00, so it has 0" : "so it has 1") != std::string::npos);
        }
    }

    TEST_CASE("Changed to 0 with an easing that swings past it, it never gets faster again") {
        Game game;
        ErrorLog errors;
        Entity entity = Game::Add();
        entity.AddComponent<SpeedComponent>();
        Game::Run(1, 0.0f);
        Game::GetScene().AnimateValue(entity, &SpeedComponent::Speed, 0.0f, { .Seconds = s_Step * 10.0f, .Ease = Ease::OutBack });

        const auto clock = entity.GetScript<Clock>();
        float last = s_Step;
        for (int i = 0; i < 12; i++) {
            const float before = clock->Seconds;
            Game::Run(1);
            CHECK(clock->Seconds - before <= last);
            last = clock->Seconds - before;
        }

        CHECK(last == 0.0f);
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("Who gets another parent while something runs goes on at its speed, also with a frozen one") {
        Game game;
        Entity entity = Game::Add(), slow = Game::GetScene().CreateEntity(), frozen = Game::GetScene().CreateEntity(), lift = Game::GetScene().CreateEntity();
        slow.AddComponent<SpeedComponent>(0.5f);
        frozen.AddComponent<SpeedComponent>(0.0f);
        Game::Run(1, 0.0f);
        const auto clock = entity.GetScript<Clock>();
        const TimeHandle slide = clock->Slide(lift);
        Game::Run(1);
        CHECK(Game::GetX(lift) == doctest::Approx(1.0f));

        entity.SetParent(slow);
        Game::Run(2);
        CHECK(clock->Seconds == s_Step * 2.0f);
        CHECK(Game::GetX(lift) == doctest::Approx(2.0f));
        entity.SetParent(frozen);
        Game::Run(2);
        CHECK(Game::GetX(lift) == doctest::Approx(2.0f));
        entity.ClearParent();
        Game::Run(6);
        CHECK(Game::GetX(lift) == doctest::Approx(8.0f));
        CHECK_FALSE(slide.IsRunning());
    }

    TEST_CASE("When what a function has captured removes an entity as it goes, the timers of that one are over") {
        Game game;
        Entity entity = Game::Add();
        Game::Run(1, 0.0f);
        Ref<Farewell> last = CreateRef<Farewell>();
        last->OnGone = [&] { Game::GetScene().RemoveEntity(entity); };
        TimeHandle holds = Game::GetScene().After(s_Step * 9.0f, [last] {});
        const TimeHandle call = entity.GetScript<Clock>()->Call(s_Step * 9.0f);
        last.reset();
        holds.Stop();
        Game::Run(2);
        CHECK_FALSE(entity.IsValid());
        CHECK_FALSE(call.IsRunning());
    }
}
