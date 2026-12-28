#include <doctest/doctest.h>

#include <Thane.h>

#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Move );

    constexpr float Step = 1.0f / 60.0f;

    const CollisionShape2D WholePicture = CollisionShape2D::Box({ 0.0f, 0.0f }, { 32.0f, 32.0f });
    const CollisionShape2D RightHalf = CollisionShape2D::Box({ 24.0f, 0.0f }, { 8.0f, 32.0f });

    Ref<Sprite> SpriteWith(const CollisionShape2D& shape, const char* tag = CollisionTags::Solid) {
        Ref<Sprite> sprite = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 });
        sprite->AddCollider({ shape, tag });

        return sprite;
    }

    Vec2f GetCenter(const Ref<Sprite>& sprite) {
        return sprite->GetPixelFromPivot({ 16.0f, 16.0f }, false, false);
    }

    Vec2f GetRightEdge(const Ref<Sprite>& sprite) {
        return sprite->GetPixelFromPivot({ 28.0f, 16.0f }, false, false);
    }

    void MoveTo(Entity entity, float x) {
        entity.GetComponent<TransformComponent>().Translation = { x, 0.0f, 0.0f };
    }

    struct Yard {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());
        Entity Box = AddBox("Box");

        Entity AddBox(const std::string& name) {
            Entity box = Area->CreateEntity(name);
            box.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.4f), CollisionTags::Solid });

            return box;
        }

        Entity AddPicture(const Ref<Sprite>& sprite) {
            Entity entity = Area->CreateEntity("Picture");
            entity.AddComponent<SpriteRendererComponent>().Sprite = sprite;
            entity.AddComponent<SpriteColliderComponent>();

            return entity;
        }

        std::vector<Hit2D> FindAt(const Vec2f& place, const char* tag = CollisionTags::Solid) {
            return Area->GetPhysics().Overlap(CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.01f), place, { tag });
        }

        bool IsSolid(float x) { return !FindAt({ x, 0.0f }).empty(); }
        bool IsSolid(const Vec2f& place) { return !FindAt(place).empty(); }

        void StepOften() {
            for (int i = 0; i < 3; i++)
                Area->GetPhysics().Step(Step);
        }
    };
}

TEST_SUITE("Shapes that stand still") {
    TEST_CASE("One that is moved, turned or scaled after a long rest is found where it is") {
        Yard yard;
        yard.StepOften();
        REQUIRE(yard.IsSolid(0.0f));

        MoveTo(yard.Box, 5.0f);
        CHECK(yard.IsSolid(5.0f));
        CHECK_FALSE(yard.IsSolid(0.0f));

        yard.StepOften();
        yard.Box.GetComponent<TransformComponent>().Scale = { 3.0f, 3.0f, 1.0f };
        CHECK(yard.IsSolid(6.0f));
    }

    TEST_CASE("A part follows its parent and the parent of its parent") {
        Yard yard;
        Entity middle = yard.Area->CreateEntity("Middle"), top = yard.Area->CreateEntity("Top");
        yard.Box.SetParent(middle);
        middle.SetParent(top);
        yard.StepOften();
        REQUIRE(yard.IsSolid(0.0f));

        MoveTo(middle, 5.0f);
        CHECK(yard.IsSolid(5.0f));

        yard.StepOften();
        MoveTo(top, 10.0f);
        CHECK(yard.IsSolid(15.0f));
        CHECK_FALSE(yard.IsSolid(5.0f));
    }

    TEST_CASE("A new parent takes its parts along, and one that lets go leaves them") {
        Yard yard;
        Entity cart = yard.Area->CreateEntity("Cart");
        MoveTo(cart, 5.0f);
        yard.StepOften();

        yard.Box.SetParent(cart);
        REQUIRE(yard.IsSolid(5.0f));
        CHECK_FALSE(yard.IsSolid(0.0f));

        cart.AddComponent<MoverComponent2D>();
        CHECK(yard.FindAt({ 5.0f, 0.0f }).at(0).Owner == cart);

        cart.RemoveComponent<MoverComponent2D>();
        CHECK(yard.FindAt({ 5.0f, 0.0f }).at(0).Owner == yard.Box);

        yard.StepOften();
        yard.Box.ClearParent();
        CHECK(yard.IsSolid(0.0f));
        CHECK_FALSE(yard.IsSolid(5.0f));
    }

    TEST_CASE("Another picture and a flip change the shape") {
        Yard yard;
        MoveTo(yard.Box, 50.0f);
        const Ref<Sprite> empty = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 });
        const Ref<Sprite> half = SpriteWith(RightHalf);
        Entity picture = yard.AddPicture(empty);
        yard.StepOften();
        CHECK_FALSE(yard.IsSolid(GetRightEdge(half)));

        picture.GetComponent<SpriteRendererComponent>().Sprite = half;
        CHECK(yard.IsSolid(GetRightEdge(half)));

        yard.StepOften();
        picture.GetComponent<SpriteRendererComponent>().FlipX = true;
        CHECK_FALSE(yard.IsSolid(GetRightEdge(half)));
    }

    TEST_CASE("An animator that is given, goes on or is taken away changes the shape") {
        Yard yard;
        MoveTo(yard.Box, 50.0f);
        const Ref<Sprite> empty = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 }), whole = SpriteWith(WholePicture);
        Entity picture = yard.AddPicture(whole);
        yard.StepOften();
        REQUIRE(yard.IsSolid(GetCenter(whole)));

        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(empty);
        book->AddFrame(whole);
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>();
        sequence->SetFlipbook(book);
        sequence->SetFramesPerSecond(10.0f);
        Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->AddSequence(Str::Move, sequence);
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(moves);
        machine->AddState(Str::Move, Str::Move);

        picture.AddComponent<SpriteAnimatorComponent>(machine);
        CHECK_FALSE(yard.IsSolid(GetCenter(whole)));

        yard.StepOften();
        picture.GetComponent<SpriteAnimatorComponent>().Animator->Update(0.1f);
        CHECK(yard.IsSolid(GetCenter(whole)));

        picture.GetComponent<SpriteAnimatorComponent>().Animator->Update(0.1f);
        yard.StepOften();
        REQUIRE_FALSE(yard.IsSolid(GetCenter(whole)));
        picture.RemoveComponent<SpriteAnimatorComponent>();
        CHECK(yard.IsSolid(GetCenter(whole)));
    }

    TEST_CASE("A shape that an asset gets later is there for everything that shows it") {
        Yard yard;
        MoveTo(yard.Box, 50.0f);
        const Ref<Sprite> sprite = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 });
        yard.AddPicture(sprite);
        MoveTo(yard.AddPicture(sprite), 10.0f);
        yard.StepOften();
        REQUIRE_FALSE(yard.IsSolid(GetCenter(sprite)));

        sprite->AddCollider({ WholePicture, CollisionTags::Solid });
        CHECK(yard.IsSolid(GetCenter(sprite)));
        CHECK(yard.IsSolid(GetCenter(sprite) + Vec2f { 10.0f, 0.0f }));
    }

    TEST_CASE("A tile and a tag that change count at once") {
        Yard yard;
        MoveTo(yard.Box, 50.0f);
        Ref<TileSet> tiles = CreateRef<TileSet>(Ref<TextureAsset>(), 16, 16);
        tiles->AddCollider(1, { CollisionShape2D::Box({ 0.0f, 0.0f }, { 16.0f, 16.0f }), CollisionTags::Solid });
        Ref<TileMap> map = CreateRef<TileMap>(tiles, 4, 4, 1.0f);
        map->AddLayer("Ground");
        Entity ground = yard.Area->CreateEntity("Ground");
        ground.AddComponent<TileMapComponent>(AssetRef<TileMap>(map));
        ground.AddComponent<TileMapColliderComponent>();
        yard.StepOften();
        REQUIRE_FALSE(yard.IsSolid({ 1.5f, -1.5f }));

        map->SetTile(0, 1, 1, 1);
        CHECK(yard.IsSolid({ 1.5f, -1.5f }));

        yard.StepOften();
        ground.GetComponent<TileMapColliderComponent>().Enabled = false;
        CHECK_FALSE(yard.IsSolid({ 1.5f, -1.5f }));

        ground.GetComponent<TileMapColliderComponent>().Enabled = true;
        yard.StepOften();
        REQUIRE(yard.IsSolid({ 1.5f, -1.5f }));
        ground.RemoveComponent<TileMapColliderComponent>();
        CHECK_FALSE(yard.IsSolid({ 1.5f, -1.5f }));

        yard.StepOften();
        auto& collider = yard.Box.GetComponent<ColliderComponent2D>();
        collider.SetTag(Collider2D::DefaultName, CollisionTags::Trigger);
        CHECK_FALSE(yard.IsSolid(50.0f));
        CHECK(yard.FindAt({ 50.0f, 0.0f }, CollisionTags::Trigger).size() == 1);

        yard.StepOften();
        collider.SetEnabled(Collider2D::DefaultName, false);
        CHECK(yard.FindAt({ 50.0f, 0.0f }, CollisionTags::Trigger).empty());
    }

    TEST_CASE("Switched off, taken away and removed ones are gone, and come back") {
        Yard yard;
        MoveTo(yard.Box, 50.0f);
        const Ref<Sprite> whole = SpriteWith(WholePicture);
        Entity picture = yard.AddPicture(whole);
        yard.StepOften();
        REQUIRE(yard.IsSolid(GetCenter(whole)));

        picture.GetComponent<SpriteColliderComponent>().Enabled = false;
        CHECK_FALSE(yard.IsSolid(GetCenter(whole)));

        yard.StepOften();
        picture.GetComponent<SpriteColliderComponent>().Enabled = true;
        CHECK(yard.IsSolid(GetCenter(whole)));

        yard.StepOften();
        picture.RemoveComponent<SpriteColliderComponent>();
        CHECK_FALSE(yard.IsSolid(GetCenter(whole)));

        yard.StepOften();
        picture.AddComponent<SpriteColliderComponent>();
        CHECK(yard.IsSolid(GetCenter(whole)));

        yard.StepOften();
        yard.Area->RemoveEntity(picture);
        CHECK_FALSE(yard.IsSolid(GetCenter(whole)));
        CHECK(yard.IsSolid(50.0f));
    }

    TEST_CASE("One that takes the place of a removed one is another one") {
        Yard yard;
        Entity last = yard.AddBox("Last");
        MoveTo(last, 5.0f);
        yard.StepOften();

        yard.Area->RemoveEntity(yard.Box);
        Entity next = yard.AddBox("Next");
        MoveTo(next, 10.0f);

        CHECK_FALSE(yard.IsSolid(0.0f));
        CHECK(yard.FindAt({ 5.0f, 0.0f }).at(0).Owner == last);
        CHECK(yard.FindAt({ 10.0f, 0.0f }).at(0).Owner == next);
    }

    TEST_CASE("What changes between two of many is found, wherever it is") {
        Yard yard;
        std::vector<Entity> boxes;
        for (int i = 0; i < 200; i++) {
            boxes.push_back(yard.AddBox("Box"));
            MoveTo(boxes.back(), 10.0f + (float)i);
        }
        yard.StepOften();

        for (size_t i : { 0, 63, 64, 127, 199 }) {
            CAPTURE(i);
            boxes[i].GetComponent<TransformComponent>().Translation.Y = 20.0f;
            CHECK(yard.IsSolid({ 10.0f + (float)i, 20.0f }));
            CHECK_FALSE(yard.IsSolid({ 10.0f + (float)i, 0.0f }));
        }
    }

    TEST_CASE("The warning about a script that moves something counts only steps in a row") {
        bool asksBeforeStep = false;
        SUBCASE("Only steps") {}
        SUBCASE("A question before each step") { asksBeforeStep = true; }

        Yard yard;
        const auto moveAndStep = [&](int times) {
            for (int i = 0; i < times; i++) {
                auto& place = yard.Box.GetComponent<TransformComponent>().Translation;
                place.X += 1.0f;
                if (asksBeforeStep)
                    CHECK(yard.IsSolid(place.X));

                yard.Area->GetPhysics().Step(Step);
            }
        };

        moveAndStep(50);
        yard.StepOften();

        WarningLog log;
        moveAndStep(59);
        CHECK(log.Warnings.empty());
        moveAndStep(1);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("is moved by a script every step") != std::string::npos);
    }
}
