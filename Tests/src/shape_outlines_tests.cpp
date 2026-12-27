#include <doctest/doctest.h>

#include <Thane.h>
#include <Debugging/ShapeOutlines.h>

#include "black_texture.h"

using namespace Thane;

namespace {
    Str( Blade );
    Str( Move  );

    const Collider2D BladeShape = { CollisionShape2D::Box({ 0.0f, 0.0f }, { 8.0f, 8.0f }), CollisionTags::Solid, Str::Blade };

    bool IsGray(const Vec4f& color) { return color.X == color.Y && color.Y == color.Z && color.X < 1.0f; }
}

TEST_SUITE("Shape outlines") {
    TEST_CASE("A sprite's shape is gray without a sprite collider") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity entity = scene->CreateEntity("Shown");
        entity.AddComponent<SpriteRendererComponent>();

        Collider2D shape = BladeShape;
        for (const char* tag : { CollisionTags::Solid, CollisionTags::Body, CollisionTags::Trigger }) {
            shape.Tag = tag;

            CHECK(IsGray(ShapeOutlines::GetSpriteShapeColor(entity, shape)));
            entity.AddComponent<SpriteColliderComponent>();
            CHECK_FALSE(IsGray(ShapeOutlines::GetSpriteShapeColor(entity, shape)));
            entity.RemoveComponent<SpriteColliderComponent>();
        }
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("An entity shows a Sprite with the shapes of its frame") {
        Ref<TextureAsset> texture = BlackTexture();
        Ref<Sprite> plain = Sprite::Create(texture), withShape = Sprite::Create(texture);
        withShape->AddCollider(BladeShape);
        Ref<TileSet> tiles = CreateRef<TileSet>(texture, 32, 32);
        tiles->AddCollider(0, BladeShape);
        Ref<Flipbook> book = CreateRef<Flipbook>();

        SUBCASE("A frame's own shape") {
            book->AddFrame(plain);
            book->AddCollider(0, BladeShape);
        }
        SUBCASE("A sprite's shape") { book->AddFrame(withShape); }
        SUBCASE("A tile's shape") { book->AddFrame(tiles, 0); }

        Ref<AnimSequence> sequence = CreateRef<AnimSequence>();
        sequence->SetFlipbook(book);
        Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->AddSequence(Str::Move, sequence);
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(moves);
        machine->AddState(Str::Move, Str::Move);

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity entity = scene->CreateEntity("Shown");
        entity.AddComponent<SpriteRendererComponent>();
        entity.AddComponent<SpriteAnimatorComponent>(machine);
        scene->UpdateScriptsAndAnimators(0.0f);

        const Ref<Sprite>& drawn = entity.GetComponent<SpriteRendererComponent>().Sprite.Get();
        REQUIRE(drawn);
        REQUIRE(drawn->GetColliders().size() == 1);
        CHECK(drawn->GetColliders()[0].Name == Str::Blade);
    }
#endif
}
