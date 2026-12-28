#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    struct Counts {
        int Created = 0;
        int Updated = 0;
        int Destroyed = 0;
        int Deleted = 0;
    };

    Counts s_Counts;

    class Counter : public NativeScript {
    public:
        ~Counter() override { s_Counts.Deleted++; }

    protected:
        void OnCreate() override { s_Counts.Created++; }
        void OnFixedUpdate(float dt) override { s_Counts.Updated++; }

        void OnDestroy() override {
            s_Counts.Destroyed++;
            CHECK(GetEntity().GetName().rfind("Counter", 0) == 0);
        }
    };

    class FrameCounter : public NativeScript {
    protected:
        void OnUpdate(float ts) override { s_Counts.Updated++; }
    };

    class Spawner : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            for (int i = 0; i < 100; i++)
                GetScene()->CreateEntity("Counter").AddComponent<NativeScriptComponent>().Bind<Counter>();
        }
    };

    Entity s_Target;

    class Remover : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            GetScene()->RemoveEntity(s_Target);
            m_StillAlive = true;
        }

        void OnDestroy() override {
            GetScene()->RemoveEntity(s_Target);
        }

    private:
        bool m_StillAlive = false;
    };

    Ref<Scene> NewScene() {
        s_Counts = {};
        return CreateRef<Scene>(RenderPassSpecification());
    }

    class SelfRemover : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            GetScene()->RemoveEntity(GetEntity());
        }
    };

    class EndsInOnCreate : public Counter {
    protected:
        void OnCreate() override {
            s_Counts.Created++;
            GetScene()->RemoveEntity(s_Target);
        }
    };

    class ChangesPhase : public Counter {
    protected:
        void OnFixedUpdate(float dt) override {
            GetComponent<NativeScriptComponent>() = std::move(NativeScriptComponent().Bind<FrameCounter>());
        }
    };

    template<typename T>
    Entity AddScripted(const Ref<Scene>& scene, const std::string& name = "Counter") {
        Entity entity = scene->CreateEntity(name);
        entity.AddComponent<NativeScriptComponent>().Bind<T>();

        return entity;
    }
}

TEST_SUITE("Scene scripts") {
    TEST_CASE("A script knows its entity and scene") {
        Ref<Scene> scene = NewScene();
        Entity entity = AddScripted<SelfRemover>(scene);
        Entity other = scene->CreateEntity();
        scene->OnPlay();

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK_FALSE(entity.IsValid());
        CHECK(other.IsValid());
    }

    TEST_CASE("An entity gives its script, or null") {
        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Counter");
        CHECK_FALSE(Entity().GetScript<Counter>());
        CHECK_FALSE(entity.GetScript<Counter>());

        entity.AddComponent<NativeScriptComponent>().Bind<Counter>();
        CHECK_FALSE(entity.GetScript<Counter>());

        scene->OnPlay();
        CHECK(entity.GetScript<Counter>());
        CHECK_FALSE(entity.GetScript<Spawner>());

        scene->RemoveEntity(entity);
        CHECK_FALSE(entity.GetScript<Counter>());
    }

    TEST_CASE("A script runs from play to stop") {
        Ref<Scene> scene = NewScene();
        AddScripted<Counter>(scene);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 0);

        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 1);

        scene->OnStop();
        CHECK(s_Counts.Destroyed == 1);
        CHECK(s_Counts.Deleted == 1);

        scene->OnPlay();
        CHECK(s_Counts.Created == 2);
    }

    TEST_CASE("A script added while playing starts on the next update") {
        Ref<Scene> scene = NewScene();
        scene->OnPlay();
        AddScripted<Counter>(scene);

        scene->OnFixedUpdateRuntime(0.1f);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 2);
    }

    TEST_CASE("Removing an entity, its parent or its scripts ends the script") {
        Ref<Scene> scene = NewScene();
        Entity alone = AddScripted<Counter>(scene);
        Entity parent = scene->CreateEntity("Parent");
        AddScripted<Counter>(scene).SetParent(parent);
        Entity stripped = AddScripted<Counter>(scene);
        scene->OnPlay();

        scene->RemoveEntity(alone);
        CHECK(s_Counts.Destroyed == 1);

        scene->RemoveEntity(parent);
        CHECK(s_Counts.Destroyed == 2);

        stripped.RemoveComponent<NativeScriptComponent>();
        CHECK(s_Counts.Destroyed == 3);
        CHECK(s_Counts.Deleted == 3);
    }

    TEST_CASE("A script can add entities while scripts run") {
        Ref<Scene> scene = NewScene();
        AddScripted<Spawner>(scene, "Spawner");
        scene->OnPlay();

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 100);
        CHECK(s_Counts.Updated == 0);

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated == 100);
    }

    TEST_CASE("A script can remove itself or an entity that hasn't run yet") {
        Ref<Scene> scene = NewScene();
        s_Target = AddScripted<Remover>(scene, "Remover");
        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK_FALSE(s_Target.IsValid());

        // Whichever of these runs first, the target never runs after it is gone
        s_Target = AddScripted<Counter>(scene);
        AddScripted<Remover>(scene, "Remover");
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated <= 1);
        CHECK(s_Counts.Deleted == 1);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated <= 1);
    }

    TEST_CASE("A script hears OnDestroy only if its OnCreate has begun") {
        Ref<Scene> scene = NewScene();
        SUBCASE("Another one removes it before") {
            // Whichever of these is first removes the other
            Entity one = AddScripted<EndsInOnCreate>(scene), other = AddScripted<EndsInOnCreate>(scene);
            s_Target = one;
            scene->OnPlay();
            CHECK_FALSE(one.IsValid());

            const int createdBefore = s_Counts.Created;
            CHECK(s_Counts.Destroyed == createdBefore - (other.IsValid() ? 1 : 0));
            CHECK(s_Counts.Deleted == 1);
        }
        SUBCASE("It ends itself") {
            s_Target = AddScripted<EndsInOnCreate>(scene);
            scene->OnPlay();
            CHECK(s_Counts.Created == 1);
            CHECK(s_Counts.Destroyed == 1);
            CHECK(s_Counts.Deleted == 1);
        }
    }

    TEST_CASE("Other scripts for an entity end the old ones, and then start") {
        Ref<Scene> scene = NewScene();
        Entity boss = AddScripted<Counter>(scene);
        scene->OnPlay();
        NativeScriptComponent& scripts = boss.GetComponent<NativeScriptComponent>();
        SUBCASE("From one that is kept") {
            const NativeScriptComponent phase = std::move(NativeScriptComponent().Bind<FrameCounter>());
            scripts = phase;
        }
        SUBCASE("From a new one") { scripts = std::move(NativeScriptComponent().Bind<FrameCounter>()); }
        SUBCASE("From another entity, which keeps its own") {
            Entity other = AddScripted<FrameCounter>(scene, "Other");
            scene->OnFixedUpdateRuntime(0.1f);
            boss.GetComponent<NativeScriptComponent>() = std::move(other.GetComponent<NativeScriptComponent>());
            CHECK(other.GetScript<FrameCounter>());
            scene->RemoveEntity(other);
            s_Counts.Updated = 0;
        }
        CHECK(s_Counts.Destroyed == 1);
        CHECK(s_Counts.Deleted == 1);
        CHECK_FALSE(boss.GetScript<Counter>());

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(boss.GetScript<FrameCounter>());
        CHECK(s_Counts.Updated == 0);
        scene->OnUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated == 1);
    }

    TEST_CASE("A script can give its own entity other scripts") {
        Ref<Scene> scene = NewScene();
        Entity boss = AddScripted<ChangesPhase>(scene);
        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Destroyed == 1);
        CHECK(s_Counts.Deleted == 1);
        CHECK(boss.GetScript<FrameCounter>());
    }

    TEST_CASE("Scripts go on when others are removed before them") {
        Ref<Scene> scene = NewScene();
        std::vector<Entity> all;
        for (int i = 0; i < 4; i++)
            all.push_back(AddScripted<Counter>(scene));
        scene->OnPlay();

        scene->RemoveEntity(all[0]);
        scene->RemoveEntity(all[1]);
        CHECK(s_Counts.Destroyed == 2);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated == 2);
        CHECK(s_Counts.Created == 4);
        CHECK(all[2].GetScript<Counter>());
        CHECK(all[3].GetScript<Counter>());
    }

    TEST_CASE("A scene that goes away stops its scripts") {
        Ref<Scene> scene = NewScene();
        AddScripted<Counter>(scene);
        scene->OnPlay();

        scene = nullptr;
        CHECK(s_Counts.Destroyed == 1);
        CHECK(s_Counts.Deleted == 1);
    }

    TEST_CASE("A scene updates without a window or a renderer") {
        Ref<Scene> scene = NewScene();
        AddScripted<FrameCounter>(scene);
        scene->CreateEntity("Camera").AddComponent<CameraComponent>();
        scene->OnPlay();

        scene->OnUpdateRuntime(0.1f);
        scene->OnUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated == 2);
    }

    TEST_CASE("A registered script can be added by name") {
        ScriptTypes::Register<Counter>("Counter");
        CHECK(ScriptTypes::GetName<Counter>() == "Counter");
        CHECK(ScriptTypes::GetName<Spawner>().empty());

        ScriptTypes::Register<Spawner>("Counter");
        CHECK(ScriptTypes::GetName<Spawner>().empty());

        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Counter");
        auto& scripts = entity.AddComponent<NativeScriptComponent>().Bind("Counter").Bind("Unknown").Scripts;
        CHECK(scripts[1].Name == "Unknown");

        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 1);
    }
}
