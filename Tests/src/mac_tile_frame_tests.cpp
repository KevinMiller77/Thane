#include <doctest/doctest.h>

#include <Thane.h>

#ifdef THN_PLATFORM_MACOS

#include "black_texture.h"
#include "drawn_picture.h"
#include "error_log.h"

using namespace Thane;

namespace {
    Str( Blade );
    Str( Door  );
}

TEST_SUITE("Shapes on frames") {
    TEST_CASE("A frame made from a tile has the shapes of the tile and of the flipbook, where the tile is drawn") {
        Ref<TileSet> tiles = CreateRef<TileSet>(BlackTexture(), 16, 16);
        tiles->AddCollider(3, { CollisionShape2D::Box({ 8.0f, 0.0f }, { 8.0f, 4.0f }), CollisionTags::Trigger, Str::Blade });

        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(tiles, 3);
        book->AddColliderToAll({ CollisionShape2D::Circle({ 0.0f, 16.0f }, 1.0f), CollisionTags::Trigger, Str::Door });

        const Sprite& shown = *book->GetSprite(0);
        CHECK(shown.GetRegion() == Recti { 16, 0, 16, 16 });
        CHECK(shown.GetWorldSize() == Vec2f(1.0f, 1.0f));
        REQUIRE(shown.GetColliders().size() == 2);

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity entity = scene->CreateEntity("Water");
        entity.GetComponent<TransformComponent>().Translation = { 5.0f, 5.0f, 0.0f };
        entity.AddComponent<SpriteRendererComponent>().Sprite = book->GetSprite(0);
        entity.AddComponent<SpriteColliderComponent>();

        std::vector<const PlacedShape2D*> shapes = scene->GetPhysics().GetShapesNear({ { 5.0f, 4.0f }, { 6.0f, 4.7f } });
        REQUIRE(shapes.size() == 1);
        CHECK(shapes[0]->Name == Str::Blade);
        CHECK(shapes[0]->Bounds.Min.X == doctest::Approx(5.0f));
        CHECK(shapes[0]->Bounds.Min.Y == doctest::Approx(4.5f));
        CHECK(shapes[0]->Bounds.Max.X == doctest::Approx(5.5f));
        CHECK(shapes[0]->Bounds.Max.Y == doctest::Approx(4.75f));
    }

    TEST_CASE("A tile that isn't square keeps its form") {
        TileSet tiles(BlackTexture(), 16, 32);

        CHECK(tiles.CreateSprite(1)->GetWorldSize() == Vec2f(1.0f, 2.0f));
    }

    TEST_CASE("A cell with a tile that isn't there stays empty, and that is one error, not one in each frame") {
        if (!DrawnPicture::CanDraw())
            return;

        const std::string white = "P6 16 8 255\n" + std::string(16 * 8 * 3, '\xff');
        Ref<TextureAsset> texture = CreateRef<TextureAsset>();
        texture->SetFile(std::vector<uint8_t>(white.begin(), white.end()));

        Ref<TileMap> map = CreateRef<TileMap>(CreateRef<TileSet>(texture, 8, 8), 3, 1, 8.0f);
        map->AddLayer("Ground", 1);
        map->SetTile(0, 0, 0, 2);
        map->SetTile(0, 1, 0, 7);

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity ground = scene->CreateEntity("Ground");
        ground.GetComponent<TransformComponent>().Translation = { 0.0f, 8.0f, 0.0f };
        ground.AddComponent<TileMapComponent>(AssetRef<TileMap>(map));

        const ErrorLog log;
        DrawnPicture picture(24, 8, [&] {
            scene->Render();
            scene->Render();
        });
        CHECK(picture.GetColor(4, 4).X == 0.0f);
        CHECK(picture.GetColor(12, 4).X == 0.0f);
        CHECK(picture.GetColor(20, 4).X == 1.0f);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("has tile 2 in column 0 and row 0 of its layer Ground, but its tile set has 2 tiles") != std::string::npos);
    }

    TEST_CASE("A tile that isn't there has no sprite") {
        TileSet tiles(BlackTexture(), 16, 16);

        CHECK(tiles.CreateSprite(3));
        CHECK_FALSE(tiles.CreateSprite(4));
    }

    TEST_CASE("A tile's sprite follows the margin and the spacing") {
        TileSet tiles(BlackTexture(), 8, 8);
        tiles.SetMargin(2);
        tiles.SetSpacing(4);

        REQUIRE(tiles.GetColumns() == 2);
        CHECK(tiles.CreateSprite(3)->GetRegion() == Recti { 14, 10, 8, 8 });
    }

    TEST_CASE("A tile stands on the flipbook's pivot, and stays one unit wide") {
        Flipbook book;
        book.AddFrame(CreateRef<TileSet>(BlackTexture(), 16, 16), 0);
        CHECK(book.GetSprite(0)->GetPivot() == Vec2f(8.0f, 8.0f));

        book.SetPivot({ 8.0f, 0.0f });
        book.SetPixelsPerUnit(64.0f);
        CHECK(book.GetSprite(0)->GetPivot() == Vec2f(8.0f, 0.0f));
        CHECK(book.GetSprite(0)->GetWorldSize() == Vec2f(1.0f, 1.0f));
    }

    TEST_CASE("A change of the tile set reaches the frame") {
        Ref<TileSet> tiles = CreateRef<TileSet>(BlackTexture(), 8, 8);
        Flipbook book;
        book.AddFrame(tiles, 0);
        CHECK(book.GetSprite(0)->GetColliders().empty());

        tiles->AddCollider(0, { CollisionShape2D::Circle({ 0.0f, 0.0f }, 1.0f), CollisionTags::Trigger, Str::Blade });
        CHECK(book.GetSprite(0)->GetColliders().size() == 1);

        Ref<Texture2D> before = book.GetTexture(0);
        tiles->SetMargin(2);
        CHECK(book.GetSprite(0)->GetRegion() == Recti { 2, 22, 8, 8 });
        CHECK(book.GetTexture(0) != before);
    }

    TEST_CASE("A frame whose tile isn't there has no picture, and that is one error until the tile set changes") {
        Ref<TileSet> tiles = CreateRef<TileSet>(BlackTexture(), 16, 16);
        Flipbook book;
        book.AddFrame(tiles, 3);
        book.AddFrame(tiles, 4);

        const ErrorLog log;
        const auto showAll = [&] {
            for (int i = 0; i < 3; i++) {
                CHECK(book.GetTexture(0));
                CHECK_FALSE(book.GetSprite(1));
                CHECK_FALSE(book.GetTexture(1));
            }
        };

        showAll();
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("has no picture in frame 1, because it is made from tile 4, and its tile set has 4 tiles") != std::string::npos);

        tiles->AddTag(0, Str::Door);
        showAll();
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("Shapes on frames made from plain textures are an error that names the frames") {
        const Collider2D blade = { CollisionShape2D::Circle({ 0.0f, 0.0f }, 1.0f), CollisionTags::Trigger, Str::Blade };
        Ref<Texture2D> texture = BlackTexture()->GetTexture();
        Flipbook book;
        book.AddFrame(texture);
        book.AddFrame(CreateRef<Sprite>());
        book.AddFrame(texture);
        ErrorLog log;

        book.AddCollider(2, blade);
        CHECK(book.GetFrame(2).Colliders.empty());
        book.AddColliderToAll(blade);
        CHECK(book.GetSprite(1)->GetColliders().size() == 1);
        book.AddFrame(texture);

        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[0].find("textures: 2.") != std::string::npos);
        CHECK(log.Errors[1].find("textures: 0, 2.") != std::string::npos);
        CHECK(log.Errors[2].find("textures: 3.") != std::string::npos);
    }
}

#endif
