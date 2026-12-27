#include <doctest/doctest.h>

#include <Thane.h>

#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Feet );
    Str( Head );

    Str( Stand );

    const AABB2D Everywhere = { { -1000.0f, -1000.0f }, { 1000.0f, 1000.0f } };

    Collider2D UnitBox(const char* name, const char* tag = CollisionTags::Solid) {
        return { CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), tag, name };
    }

    Entity AddBox(const Ref<Scene>& scene, const Vec3f& position) {
        Entity entity = scene->CreateEntity("Box");
        entity.GetComponent<TransformComponent>().Translation = position;
        entity.AddComponent<ColliderComponent2D>().Add(UnitBox(Str::Feet));

        return entity;
    }

    void CheckBounds(const Ref<Scene>& scene, const AABB2D& expected) {
        auto shapes = scene->GetPhysics().GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 1);
        CHECK(shapes[0]->Bounds.Min.X == doctest::Approx(expected.Min.X));
        CHECK(shapes[0]->Bounds.Min.Y == doctest::Approx(expected.Min.Y));
        CHECK(shapes[0]->Bounds.Max.X == doctest::Approx(expected.Max.X));
        CHECK(shapes[0]->Bounds.Max.Y == doctest::Approx(expected.Max.Y));
    }

    Ref<AnimStateMachine> MakeWolfMachine() {
        Ref<Sprite> wolf = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 });
        wolf->AddCollider({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 32.0f, 32.0f }), CollisionTags::Body });

        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(wolf);

        Ref<AnimSequence> stand = CreateRef<AnimSequence>();
        stand->SetFlipbook(book);

        Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->AddSequence(Str::Stand, stand);

        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(moves);
        machine->AddState(Str::Stand, Str::Stand);

        return machine;
    }

    class WolfDen : public NativeScript {
    public:
        static inline size_t ShapesOnceMade = 0;

    protected:
        void OnFixedUpdate(float dt) override {
            Entity wolf = GetScene()->CreateEntity("Wolf");
            wolf.AddComponent<SpriteRendererComponent>();
            wolf.AddComponent<SpriteAnimatorComponent>(MakeWolfMachine());
            wolf.AddComponent<SpriteColliderComponent>();

            ShapesOnceMade = GetScene()->GetPhysics().GetShapesNear(Everywhere).size();
        }
    };
}

TEST_SUITE("PhysicsWorld2D") {
    TEST_CASE("Shapes are where their entity is") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity box = AddBox(scene, { 5.0f, 2.0f, 0.0f });
        CheckBounds(scene, { { 5.0f, 2.0f }, { 6.0f, 3.0f } });

        auto& transform = box.GetComponent<TransformComponent>();
        transform.Translation = { -3.0f, 0.0f, 0.0f };
        CheckBounds(scene, { { -3.0f, 0.0f }, { -2.0f, 1.0f } });

        transform.Scale = { 2.0f, 3.0f, 1.0f };
        CheckBounds(scene, { { -3.0f, 0.0f }, { -1.0f, 3.0f } });

        transform.Scale = { -2.0f, 3.0f, 1.0f };
        CheckBounds(scene, { { -5.0f, 0.0f }, { -3.0f, 3.0f } });
    }

    TEST_CASE("Round shapes grow by the larger side") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity ball = scene->CreateEntity("Ball");
        ball.GetComponent<TransformComponent>().Scale = { 1.0f, -3.0f, 1.0f };
        ball.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.5f), CollisionTags::Body, Str::Feet });

        CheckBounds(scene, { { -1.5f, -1.5f }, { 1.5f, 1.5f } });
    }

    TEST_CASE("A child's shapes go with its parent") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity parent = scene->CreateEntity("Parent");
        AddBox(scene, { 1.0f, 0.0f, 0.0f }).SetParent(parent);

        parent.GetComponent<TransformComponent>().Translation = { 10.0f, 0.0f, 0.0f };
        CheckBounds(scene, { { 11.0f, 0.0f }, { 12.0f, 1.0f } });
    }

    TEST_CASE("A child's shapes are mirrored with it, and shrink with it") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity box = AddBox(scene, { 1.0f, 0.0f, 0.0f });
        box.SetParent(scene->CreateEntity("Parent"));

        auto& transform = box.GetComponent<TransformComponent>();
        transform.Scale = { -2.0f, 3.0f, 1.0f };
        CheckBounds(scene, { { -1.0f, 0.0f }, { 1.0f, 3.0f } });

        transform.Scale = { 0.0f, 0.0f, 1.0f };
        CheckBounds(scene, { { 1.0f, 0.0f }, { 1.0f, 0.0f } });
    }

    TEST_CASE("Only shapes near the area are found") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, { 0.0f, 0.0f, 0.0f });
        AddBox(scene, { 1.5f, 0.0f, 0.0f });
        AddBox(scene, { 90.0f, 0.0f, 0.0f });

        CHECK(scene->GetPhysics().GetShapesNear({ { 0.0f, 0.0f }, { 1.2f, 1.0f } }).size() == 1);
        CHECK(scene->GetPhysics().GetShapesNear({ { 0.0f, 0.0f }, { 1.6f, 1.0f } }).size() == 2);
    }

    TEST_CASE("Changes to a collider count, and unchanged shapes stay the same one") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        PhysicsWorld2D& physics = scene->GetPhysics();
        auto& collider = AddBox(scene, { 0.0f, 0.0f, 0.0f }).GetComponent<ColliderComponent2D>();
        uint32_t feet = physics.GetShapesNear(Everywhere)[0]->ID;

        collider.Add(UnitBox(Str::Head, CollisionTags::Body));
        auto shapes = physics.GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 2);
        CHECK(shapes[0]->ID == feet);
        CHECK(shapes[1]->Name == Str::Head);
        CHECK(shapes[1]->Tag != shapes[0]->Tag);

        collider.SetEnabled(Str::Feet, false);
        CHECK(physics.GetShapesNear(Everywhere).size() == 1);

        collider.SetEnabled(Str::Feet, true);
        shapes = physics.GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 2);
        CHECK(shapes[1]->Name == Str::Feet);
        CHECK(shapes[1]->ID != feet);
    }

    TEST_CASE("Removed entities and components are gone") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity first = AddBox(scene, { 0.0f, 0.0f, 0.0f });
        Entity second = AddBox(scene, { 5.0f, 0.0f, 0.0f });
        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).size() == 2);

        scene->RemoveEntity(first);
        second.RemoveComponent<ColliderComponent2D>();
        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).empty());
    }

    TEST_CASE("A shape with a tag nobody made meets nothing") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, { 0.0f, 0.0f, 0.0f }).GetComponent<ColliderComponent2D>().Add(UnitBox(Str::Head, "Sollid"));

        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).size() == 1);
    }

    TEST_CASE("An animated thing has its shapes as soon as a script makes it") {
        WarningLog log;
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->OnPlay();

        Entity player = AddBox(scene, { 0.0f, 0.0f, 0.0f });
        player.AddComponent<MoverComponent2D>();
        scene->CreateEntity("Den").AddComponent<NativeScriptComponent>().Bind<WolfDen>();

        scene->OnFixedUpdateRuntime(1.0f / 60.0f);
        CHECK(WolfDen::ShapesOnceMade == 2);
        CHECK(scene->GetPhysics().GetTouching(player).size() == 1);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("Shapes drawn on a sprite are placed from its pivot") {
        Ref<Sprite> tree = Sprite::Create(nullptr, Recti { 0, 0, 32, 64 });
        tree->SetPixelsPerUnit(16.0f);
        tree->SetPivot({ 8.0f, 0.0f });
        tree->AddCollider({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 16.0f, 8.0f }), CollisionTags::Solid });

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity entity = scene->CreateEntity("Tree");
        entity.GetComponent<TransformComponent>().Translation = { 10.0f, 5.0f, 0.0f };
        auto& shown = entity.AddComponent<SpriteRendererComponent>();
        shown.Sprite = tree;
        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).empty());

        auto& collider = entity.AddComponent<SpriteColliderComponent>();
        CheckBounds(scene, { { 9.5f, 5.0f }, { 10.5f, 5.5f } });
        uint32_t trunk = scene->GetPhysics().GetShapesNear(Everywhere)[0]->ID;

        SUBCASE("Flipping the picture flips them") {
            shown.FlipY = true;
            CheckBounds(scene, { { 9.5f, 4.5f }, { 10.5f, 5.0f } });
            CHECK(scene->GetPhysics().GetShapesNear(Everywhere)[0]->ID == trunk);
        }

        SUBCASE("Another sprite brings its own") {
            shown.Sprite = Sprite::Create(nullptr, Recti { 0, 0, 8, 8 });
            CHECK(scene->GetPhysics().GetShapesNear(Everywhere).empty());
        }

        SUBCASE("They can be switched off") {
            collider.Enabled = false;
            CHECK(scene->GetPhysics().GetShapesNear(Everywhere).empty());
        }

        SUBCASE("The entity can have shapes of its own too") {
            entity.AddComponent<ColliderComponent2D>().Add(UnitBox(Str::Feet));
            CHECK(scene->GetPhysics().GetShapesNear(Everywhere).size() == 2);

            entity.RemoveComponent<SpriteColliderComponent>();
            CHECK(scene->GetPhysics().GetShapesNear(Everywhere).size() == 1);
        }
    }

    TEST_CASE("Two shapes on one sprite are two shapes") {
        Ref<Sprite> gate = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 });
        gate->AddCollider({ CollisionShape2D::Circle({ 4.0f, 0.0f }, 4.0f), CollisionTags::Solid });
        gate->AddCollider({ CollisionShape2D::Circle({ 28.0f, 0.0f }, 4.0f), CollisionTags::Solid });

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity entity = scene->CreateEntity("Gate");
        entity.AddComponent<SpriteRendererComponent>().Sprite = gate;
        entity.AddComponent<SpriteColliderComponent>();

        auto shapes = scene->GetPhysics().GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 2);
        CHECK(shapes[0]->Bounds.Max.X - shapes[0]->Bounds.Min.X == doctest::Approx(0.25f));
        uint32_t first = shapes[0]->ID, second = shapes[1]->ID;

        entity.GetComponent<SpriteRendererComponent>().FlipX = true;
        shapes = scene->GetPhysics().GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 2);
        CHECK(shapes[0]->ID == first);
        CHECK(shapes[1]->ID == second);
    }
}
