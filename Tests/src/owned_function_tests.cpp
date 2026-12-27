#include <doctest/doctest.h>

#include <functional>
#include <vector>

#include <Core/LayerStack.h>
#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    struct Bell {};
    struct Alarm {};
    struct Fire {};

    using Number = OwnedFunction<int()>;
    static_assert(!std::is_constructible_v<OwnedFunction<float()>, Number>);

    std::function<Number()> s_Give;
    std::function<void(NativeScript&)> s_OnBell;
    std::vector<Number> s_Given;
    bool s_IsDeleted = false;

    class Giver : public NativeScript, public EventListener<Alarm> {
    protected:
        void OnCreate() override {
            Give();
            Listen<Bell>([this] {
                if (s_OnBell)
                    s_OnBell(*this);
            });
        }

        void OnFixedUpdate(float) override { Give(); }
        void OnUpdate(float) override { Give(); }
        void OnEvent(const Alarm&) override { Give(); }

    private:
        void Give() {
            if (s_Give)
                s_Given.push_back(s_Give());
        }
    };

    class Mortal : public Giver {
    public:
        ~Mortal() override { s_IsDeleted = true; }
    };

    class LastWords : public NativeScript {
    protected:
        void OnDestroy() override { s_Given.push_back([] { return 1; }); }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() {
            s_Given.push_back([] { return 1; });
            Events::Send(Fire());
            s_Given.push_back([] { return 2; });
        }
    };

    class TooLate : public NativeScript {
    public:
        ~TooLate() override {
            s_Given.push_back([] { return 1; });
            Events::Send(Fire());
            s_Given.push_back([] { return 2; });
        }
    };

    class HearsItself : public NativeScript, public EventListener<Fire> {
    public:
        HearsItself() { Events::Send(Fire()); }
        ~HearsItself() override { Events::Send(Fire()); }

    protected:
        void OnEvent(const Fire&) override { s_Given.push_back([] { return 6; }); }
    };

    class RemovesInDestructor : public NativeScript {
    public:
        ~RemovesInDestructor() override { s_Next.GetScene()->RemoveEntity(s_Next); }

        static inline Entity s_Next;
    };

    struct Outsider : EventListener<Fire> {
        Number Given;

        void OnEvent(const Fire&) override { Given = [] { return 3; }; }
    };

    class HearsFire : public NativeScript, public EventListener<Fire> {
    protected:
        void OnEvent(const Fire&) override { s_Given.push_back([] { return 4; }); }
    };

    struct GivingLayer : Layer {
        Number Given;

        void OnAttach() override { Given = [] { return 5; }; }
    };

    struct Stage {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());

        Stage() { Area->OnPlay(); }

        ~Stage() {
            s_Give = nullptr;
            s_OnBell = nullptr;
            s_Given.clear();
        }

        template<typename T = Giver>
        Entity Add() {
            Entity entity = Area->CreateEntity();
            entity.AddComponent<NativeScriptComponent>().Bind<T>();
            Area->OnFixedUpdateRuntime(0.1f);

            return entity;
        }
    };
}

TEST_SUITE("OwnedFunction") {
    TEST_CASE("It is called with its arguments, and does nothing without a function") {
        OwnedFunction<int(int, int)> add = [](int left, int right) { return left + right; };
        CHECK(add);
        CHECK(add(2, 3) == 5);

        OwnedFunction<void()> nothing;
        CHECK_FALSE(nothing);
        nothing();
        CHECK_FALSE(Number(nullptr));
        CHECK_FALSE(Number(std::function<int()>()));
    }

    TEST_CASE("Given while no script runs, it always counts") {
        Stage stage;
        Number given = [] { return 7; };

        Entity entity = stage.Add();
        stage.Area->RemoveEntity(entity);
        stage.Area->OnStop();
        CHECK(given() == 7);
    }

    TEST_CASE("It ends with the script that ran when it was given") {
        using Moment = std::function<void(Stage&, Entity&)>;

        const Moment moments[] = {
            [](Stage& stage, Entity& entity) {
                stage.Area->RemoveEntity(entity);
                entity = stage.Area->CreateEntity();
                entity.AddComponent<NativeScriptComponent>().Bind<Giver>();
                stage.Area->OnPlay();
            },
            [](Stage& stage, Entity&) { stage.Area->UpdateScriptsAndAnimators(0.1f); },
            [](Stage& stage, Entity&) { stage.Area->OnFixedUpdateRuntime(0.1f); },
            [](Stage&, Entity&) { Events::Send(Alarm()); },
            [](Stage&, Entity&) { Events::Send(Bell()); }
        };

        const Moment ends[] = {
            [](Stage& stage, Entity& entity) { stage.Area->RemoveEntity(entity); },
            [](Stage&, Entity& entity) { entity.RemoveComponent<NativeScriptComponent>(); },
            [](Stage& stage, Entity&) { stage.Area->OnStop(); }
        };

        for (const Moment& giveIn : moments) {
            for (const Moment& endScript : ends) {
                Stage stage;
                Entity entity = stage.Add();
                s_Give = [] { return Number([] { return 1; }); };
                s_OnBell = [](NativeScript&) { s_Given.push_back(s_Give()); };

                giveIn(stage, entity);
                REQUIRE(s_Given.size() == 1);
                const Number given = s_Given[0];
                CHECK(given() == 1);

                endScript(stage, entity);
                CHECK_FALSE(given);
                CHECK(given() == 0);
            }
        }
    }

    TEST_CASE("Each function belongs to its own script, also when one runs inside the call of another") {
        Stage stage;
        Entity outer = stage.Add();
        s_OnBell = [&](NativeScript& script) {
            if (script.GetEntity() != outer)
                s_Given.push_back([] { return 2; });
        };
        Entity inner = stage.Add();

        s_Give = [&] {
            s_Give = nullptr;
            Events::Send(Bell());
            return Number([] { return 1; });
        };
        stage.Area->OnFixedUpdateRuntime(0.1f);
        REQUIRE(s_Given.size() == 2);

        stage.Area->RemoveEntity(inner);
        CHECK_FALSE(s_Given[0]);
        CHECK(s_Given[1]() == 1);

        stage.Area->RemoveEntity(outer);
        CHECK_FALSE(s_Given[1]);
    }

    TEST_CASE("Given while a script's event is heard, it belongs to who hears it") {
        Stage stage;
        Entity sender = stage.Add();

        Outsider outsider;
        Entity hearing = stage.Add<HearsFire>();
        Number given;
        const Listener listener = Events::Listen<Fire>([&](const Fire&) { given = [] { return 2; }; });
        s_OnBell = [](NativeScript&) {
            Events::Send(Fire());
            s_Given.push_back([] { return 1; });
        };

        Events::Send(Bell());
        REQUIRE(s_Given.size() == 2);
        CHECK(s_Given[0]() == 4);
        CHECK(s_Given[1]() == 1);

        stage.Area->RemoveEntity(hearing);
        CHECK_FALSE(s_Given[0]);
        CHECK(s_Given[1]() == 1);

        stage.Area->RemoveEntity(sender);
        CHECK_FALSE(s_Given[1]);
        CHECK(given() == 2);
        CHECK(outsider.Given() == 3);
    }

    TEST_CASE("Given by a layer in OnAttach, it belongs to the layer, also when a script pushes it") {
        Stage stage;
        Entity pushing = stage.Add();

        LayerStack stack;
        const Ref<GivingLayer> layer = CreateRef<GivingLayer>();
        const Ref<GivingLayer> overlay = CreateRef<GivingLayer>();
        s_OnBell = [&](NativeScript&) {
            stack.PushLayer(layer);
            stack.PushOverlay(overlay);
            s_Given.push_back([] { return 1; });
        };
        Events::Send(Bell());

        stage.Area->RemoveEntity(pushing);
        CHECK(layer->Given() == 5);
        CHECK(overlay->Given() == 5);
        REQUIRE(s_Given.size() == 1);
        CHECK_FALSE(s_Given[0]);
    }

    TEST_CASE("Given in OnDestroy, it is never called") {
        Stage stage;
        stage.Area->RemoveEntity(stage.Add<LastWords>());

        REQUIRE(s_Given.size() == 1);
        CHECK_FALSE(s_Given[0]);
    }

    TEST_CASE("Given in the constructor or destructor of a script, it isn't kept, and an error says what to do") {
        Stage stage;
        Outsider outsider;
        std::string script;

        ErrorLog log;
        SUBCASE("Constructor") {
            stage.Add<TooEarly>();
            script = "TooEarly";
        }
        SUBCASE("Destructor") {
            stage.Area->RemoveEntity(stage.Add<TooLate>());
            script = "TooLate";
        }

        REQUIRE(s_Given.size() == 2);
        CHECK_FALSE(s_Given[0]);
        CHECK_FALSE(s_Given[1]);

        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[1].find(script + " gives a function in its constructor, its destructor or where a field is declared") != std::string::npos);
        CHECK(log.Errors[1].find("Use OnCreate") != std::string::npos);

        CHECK(outsider.Given() == 3);
        CHECK(Number([] { return 4; })() == 4);
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("While another script runs, it isn't kept for that one either") {
        Stage running;
        Stage other;
        Entity owner = running.Add();
        Entity late = other.Add<TooLate>();

        SUBCASE("Constructor") { s_OnBell = [&](NativeScript&) { other.Add<TooEarly>(); }; }
        SUBCASE("Destructor") { s_OnBell = [&](NativeScript&) { other.Area->RemoveEntity(late); }; }

        const std::function<void(NativeScript&)> makeOrDelete = s_OnBell;
        s_OnBell = [&](NativeScript& script) {
            makeOrDelete(script);
            REQUIRE(s_Given.size() == 2);
            s_Given.push_back([] { return 1; });
        };

        ErrorLog log;
        Events::Send(Bell());
        CHECK(log.Errors.size() == 2);
        REQUIRE(s_Given.size() == 3);
        CHECK_FALSE(s_Given[0]);
        CHECK_FALSE(s_Given[1]);
        CHECK(s_Given[2]() == 1);

        running.Area->RemoveEntity(owner);
        CHECK_FALSE(s_Given[2]);
    }

    TEST_CASE("A script doesn't hear what its own constructor and destructor send") {
        Stage stage;
        ErrorLog log;
        Entity entity = stage.Add<HearsItself>();
        CHECK(s_Given.empty());

        Events::Send(Fire());
        REQUIRE(s_Given.size() == 1);
        CHECK(s_Given[0]() == 6);

        stage.Area->RemoveEntity(entity);
        CHECK(s_Given.size() == 1);
        CHECK_FALSE(s_Given[0]);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("The destructor of a script can remove another script") {
        Stage stage;
        Entity first = stage.Add<RemovesInDestructor>();
        RemovesInDestructor::s_Next = stage.Add<Mortal>();
        s_IsDeleted = false;

        stage.Area->RemoveEntity(first);
        CHECK(s_IsDeleted);
        CHECK_FALSE(RemovesInDestructor::s_Next.IsValid());
    }

    TEST_CASE("What a function gives while it is called has the same owner") {
        Stage stage;
        s_Give = [] {
            return Number([] {
                s_Given.push_back([] { return 2; });
                return 1;
            });
        };
        Entity entity = stage.Area->CreateEntity();
        entity.AddComponent<NativeScriptComponent>().Bind<Giver>();
        stage.Area->OnPlay();
        s_Give = nullptr;

        const Number given = s_Given[0];
        given();
        REQUIRE(s_Given.size() == 2);
        CHECK(s_Given[1]() == 2);

        stage.Area->RemoveEntity(entity);
        CHECK_FALSE(s_Given[1]);
    }

    TEST_CASE("One without a script gives functions without one, also when a script calls it") {
        Stage stage;
        const Number free = [] {
            s_Given.push_back([] { return 2; });
            return 1;
        };

        Entity entity = stage.Add();
        s_OnBell = [&](NativeScript&) { free(); };
        Events::Send(Bell());

        stage.Area->RemoveEntity(entity);
        REQUIRE(s_Given.size() == 1);
        CHECK(s_Given[0]() == 2);
    }

    TEST_CASE("A script can remove itself and the function while the function runs") {
        Stage stage;
        Entity entity = stage.Add<Mortal>();
        s_IsDeleted = false;

        s_OnBell = [&](NativeScript& script) {
            s_Given.push_back([&stage, own = &script, kept = CreateRef<int>(1)] {
                const std::weak_ptr<int> captured = kept;
                stage.Area->RemoveEntity(own->GetEntity());
                s_Given.clear();
                CHECK_FALSE(s_IsDeleted);
                CHECK_FALSE(captured.expired());

                return 1;
            });
        };
        Events::Send(Bell());

        CHECK(s_Given[0]() == 1);
        CHECK(s_IsDeleted);
        CHECK_FALSE(entity.IsValid());
    }
}
