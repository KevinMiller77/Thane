#include <doctest/doctest.h>

#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Core/AppSteps.h>
#include <Scene/ComponentTypes.h>

#include "app_frame.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( Run   );
    Str( Speed );

    constexpr float s_Step = 0.25f;
    constexpr uint32 s_MaxSteps = 5;

    struct Honk {};

    class Clock : public NativeScript {
    public:
        TimeHandle Call(float seconds, const AfterOptions& options = {}) { return After(seconds, [this] { Calls++; }, options); }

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
}
