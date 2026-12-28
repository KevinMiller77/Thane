#include <doctest/doctest.h>

#include <Thane.h>

#ifdef THN_PLATFORM_MACOS

#include "drawn_picture.h"
#include "error_log.h"

using namespace Thane;

namespace {
    constexpr float ViewSize = 10.0f;

    const Mat4f View = Mat4f::orthographic(0.0f, ViewSize, ViewSize, 0.0f, -100.0f, 100.0f);

    Mat4f ViewAround(const Vec2f& middle, float halfSize, float turn = 0.0f) {
        const Mat4f camera = Mat4f::translation({ middle.X, middle.Y, 0.0f }) * Mat4f::rotation({ 0.0f, 0.0f, turn });
        return Mat4f::orthographic(-halfSize, halfSize, halfSize, -halfSize, -100.0f, 100.0f) * camera.invertMatrix();
    }

    // The same picture, but it is taken for one with perspective, so nothing is left out
    Mat4f WithEverything(Mat4f view) {
        view[3].X = 1e-30f;
        return view;
    }

    Ref<TextureAsset> TextureOfManyColors() {
        std::string file = "P6 64 64 255\n";
        for (int i = 0; i < 64 * 64; i++)
            file += { (char)(i % 64 * 4), (char)(i / 64 * 4), (char)(128 + i % 7 * 16) };

        Ref<TextureAsset> texture = CreateRef<TextureAsset>();
        texture->SetFile(std::vector<uint8_t>(file.begin(), file.end()));

        return texture;
    }

    Ref<TileMap> MapOfManyTiles(uint32_t width, uint32_t height) {
        Ref<TileMap> map = CreateRef<TileMap>(CreateRef<TileSet>(TextureOfManyColors(), 16, 16), width, height, 1.0f);
        map->AddLayer("Ground");
        for (uint32_t i = 0; i < width * height; i++)
            map->SetTile(0, i % width, i / width, (int32_t)(i * 7 % 16));

        return map;
    }

    struct Stage {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());

        TransformComponent& Add(const Vec2f& place) {
            Entity entity = Area->CreateEntity("Thing");
            entity.AddComponent<SpriteRendererComponent>();
            auto& transform = entity.GetComponent<TransformComponent>();
            transform.Translation = { place.X, place.Y, 0.0f };

            return transform;
        }

        Entity AddMap(const Ref<TileMap>& map, const TransformComponent& place) {
            Entity entity = Area->CreateEntity("Map");
            entity.AddComponent<TileMapComponent>(AssetRef<TileMap>(map));
            entity.GetComponent<TransformComponent>() = place;

            return entity;
        }

        Renderer2DStatistics Draw(const Mat4f& view, bool overlay = false) {
            Renderer2D::EndScene();
            Renderer2D::BeginScene(view, false);
            Area->Render(overlay);

            return Renderer2D::GetStats();
        }

        uint32_t Count(const Mat4f& view = View, bool overlay = false) {
            uint32_t count = 0;
            DrawnPicture picture(8, 8, [&] { count = Draw(view, overlay).QuadCount; });

            return count;
        }

        uint32_t CountLines() {
            uint32_t count = 0;
            DrawnPicture picture(8, 8, [&] { count = Draw(View).LineCount; });

            return count;
        }

        bool IsDrawnAt(Entity entity, const Vec2f& place) {
            entity.GetComponent<TransformComponent>().Translation = { place.X, place.Y, 0.0f };
            return Count() == 1;
        }
    };

    constexpr int Size = 48;

    int CountPainted(Stage& stage, const Mat4f& view) {
        DrawnPicture picture(Size, Size, [&] { stage.Draw(view); });

        int painted = 0;
        for (int i = 0; i < Size * Size; i++)
            painted += picture.GetColor(i % Size, i / Size).Z > 0.0f;

        return painted;
    }

    void CheckSamePicture(Stage& stage, const Mat4f& view) {
        uint32_t seen = 0, all = 0;
        DrawnPicture picture(Size, Size, [&] { seen = stage.Draw(view).QuadCount; });
        DrawnPicture whole(Size, Size, [&] { all = stage.Draw(WithEverything(view)).QuadCount; });
        CHECK(seen > 0);
        CHECK(seen < all);

        int different = 0, painted = 0;
        for (int i = 0; i < Size * Size; i++) {
            const Vec4f expected = whole.GetColor(i % Size, i / Size);
            different += !(picture.GetColor(i % Size, i / Size) == expected);
            painted += expected.Z > 0.0f;
        }
        CHECK(different == 0);
        CHECK(painted > 0);
    }
}

TEST_SUITE("What is off screen isn't drawn") {
    TEST_CASE("A thing is drawn up to its own size beyond each edge and corner") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        stage.Add({});
        Entity thing = stage.Area->FindEntity("Thing");

        for (int x = -1; x <= 1; x++) {
            for (int y = -1; y <= 1; y++) {
                CAPTURE(x);
                CAPTURE(y);
                const Vec2f middle(5.0f, 5.0f), way((float)x, (float)y);
                CHECK(stage.IsDrawnAt(thing, middle + way * 5.0f));
                CHECK(stage.IsDrawnAt(thing, middle + way * 6.4f));
                if (x != 0 || y != 0)
                    CHECK_FALSE(stage.IsDrawnAt(thing, middle + way * 6.6f));
            }
        }
    }

    TEST_CASE("A turned or enlarged one reaches as far as its corners do") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        TransformComponent& transform = stage.Add({ -5.0f, 5.0f });
        transform.Scale = { 4.0f, 1.0f, 1.0f };
        CHECK(stage.Count() == 1);

        transform.Rotation.Z = MATH_PI * 0.5f;
        CHECK(stage.Count() == 0);

        transform.Rotation.Z = MATH_PI * 0.25f;
        CHECK(stage.Count() == 1);
        transform.Translation.X = -5.4f;
        CHECK(stage.Count() == 0);

        transform.Scale = { -40.0f, 40.0f, 1.0f };
        CHECK(stage.Count() == 1);
    }

    TEST_CASE("What counts is where the picture is, not its pivot") {
        if (!DrawnPicture::CanDraw())
            return;

        Ref<Sprite> sprite = Sprite::Create(TextureOfManyColors(), Recti { 0, 0, 32, 32 });
        sprite->SetPixelsPerUnit(32.0f);
        sprite->SetPivot({ -64.0f, 16.0f });

        Stage stage;
        Entity entity = stage.Area->CreateEntity("Sign");
        auto& renderer = entity.AddComponent<SpriteRendererComponent>();
        renderer.Sprite = sprite;
        CHECK(stage.IsDrawnAt(entity, { -3.9f, 5.0f }));
        CHECK_FALSE(stage.IsDrawnAt(entity, { -4.1f, 5.0f }));
        CHECK_FALSE(stage.IsDrawnAt(entity, { 13.9f, 5.0f }));

        renderer.FlipX = true;
        CHECK_FALSE(stage.IsDrawnAt(entity, { -3.9f, 5.0f }));
        CHECK(stage.IsDrawnAt(entity, { 13.9f, 5.0f }));
        CHECK_FALSE(stage.IsDrawnAt(entity, { 14.1f, 5.0f }));

        renderer.FlipX = false;
        entity.GetComponent<TransformComponent>().Scale.X = -1.0f;
        CHECK(stage.IsDrawnAt(entity, { 13.9f, 5.0f }));
        CHECK_FALSE(stage.IsDrawnAt(entity, { -3.9f, 5.0f }));
    }

    TEST_CASE("A child is judged by itself") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        stage.Add({ -100.0f, 0.0f });
        stage.Area->FindEntity("Thing").SetName("Parent");
        stage.Add({ 105.0f, 5.0f });
        Entity parent = stage.Area->FindEntity("Parent"), child = stage.Area->FindEntity("Thing");
        child.SetParent(parent);
        CHECK(stage.Count() == 1);

        parent.GetComponent<TransformComponent>().Translation = { 5.0f, 5.0f, 0.0f };
        CHECK(stage.Count() == 1);

        child.GetComponent<TransformComponent>().Translation = { 1.0f, 1.0f, 0.0f };
        CHECK(stage.Count() == 2);
    }

    TEST_CASE("Zoom, shake and a turned camera change what is seen at once") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        stage.Add({ 6.8f, 0.0f }).Scale = { 0.1f, 0.1f, 1.0f };
        CHECK(stage.Count(ViewAround({ 0.0f, 0.0f }, 5.0f)) == 0);
        CHECK(stage.Count(ViewAround({ 0.0f, 0.0f }, 10.0f)) == 1);
        CHECK(stage.Count(ViewAround({ 2.0f, 0.0f }, 5.0f)) == 1);
        CHECK(stage.Count(ViewAround({ 0.0f, 0.0f }, 5.0f, MATH_PI * 0.25f)) == 1);
    }

    TEST_CASE("With perspective everything is drawn") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        stage.Add({ 500.0f, 0.0f });
        CHECK(stage.Count(Mat4f::perspective(60.0f, 1.0f, 0.1f, 100.0f)) == 1);
    }

    TEST_CASE("Of a large map only the cells near the picture are drawn") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        stage.AddMap(MapOfManyTiles(60, 60), Vec3f(-20.0f, 40.0f, 0.0f));
        const uint32_t count = stage.Count();
        CHECK(count >= 100);
        CHECK(count <= 14 * 14);
        CHECK(stage.Count(ViewAround({ 500.0f, 0.0f }, 5.0f)) == 0);
    }

    TEST_CASE("The picture is the same as with everything drawn, however a map lies") {
        if (!DrawnPicture::CanDraw())
            return;

        TransformComponent place(Vec3f(-20.0f, 40.0f, 0.0f));
        SUBCASE("Upright") {}
        SUBCASE("Turned") {
            place.Translation = { -15.0f, 10.0f, 0.0f };
            place.Rotation.Z = 0.6f;
        }
        SUBCASE("Flipped") {
            place.Translation = { 30.0f, -20.0f, 0.0f };
            place.Scale = { -1.0f, -1.0f, 1.0f };
        }
        SUBCASE("Scaled and turned") {
            place.Translation = { 25.0f, 35.0f, 0.0f };
            place.Scale = { -1.5f, 0.7f, 1.0f };
            place.Rotation.Z = -0.4f;
        }
        SUBCASE("Turned out of the picture") {
            place.Translation = { -15.0f, 25.0f, 0.0f };
            place.Rotation = { 0.7f, 0.5f, 0.3f };
        }
        SUBCASE("Only its corner is seen") { place.Translation = { 6.3f, 4.2f, 0.0f }; }

        Stage stage;
        stage.AddMap(MapOfManyTiles(50, 50), place);
        const Ref<Sprite> sprite = Sprite::Create(TextureOfManyColors());
        for (int i = 0; i < 60; i++) {
            Entity thing = stage.Area->CreateEntity("Thing");
            thing.AddComponent<SpriteRendererComponent>().Sprite = sprite;
            auto& transform = thing.GetComponent<TransformComponent>();
            transform.Translation = { (float)(i * 7 % 30) - 10.0f, (float)(i * 11 % 30) - 10.0f, 0.0f };
            transform.Scale = { 0.5f + (float)(i % 3) * 0.5f, i % 2 ? 0.6f : -0.9f, 1.0f };
            transform.Rotation.Z = (float)i;
        }

        CheckSamePicture(stage, View);
        CheckSamePicture(stage, ViewAround({ 4.0f, 6.0f }, 3.0f, 0.5f));
    }

    TEST_CASE("The picture is the same with children of a turned and scaled parent") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        Entity parent = stage.Area->CreateEntity("Parent");
        const Ref<Sprite> sprite = Sprite::Create(TextureOfManyColors());
        for (int i = 0; i < 100; i++) {
            Entity child = stage.Area->CreateEntity("Child");
            child.AddComponent<SpriteRendererComponent>().Sprite = sprite;
            auto& transform = child.GetComponent<TransformComponent>();
            transform.Translation = { (float)(i % 10) * 2.0f - 10.0f, (float)(i / 10) * 2.0f - 10.0f, 0.0f };
            transform.Rotation.Z = (float)i;
            transform.InheritScale = i % 2 == 0;
            child.SetParent(parent);
        }

        auto& transform = parent.GetComponent<TransformComponent>();
        transform.Translation = { 5.0f, 5.0f, 0.0f };
        transform.Rotation.Z = 0.7f;
        transform.Scale = { 1.8f, 1.4f, 1.0f };
        CheckSamePicture(stage, View);
        CheckSamePicture(stage, ViewAround({ 4.0f, 6.0f }, 3.0f, 0.5f));
    }

    TEST_CASE("The outline of a shape that is larger than its picture is drawn when only the shape reaches in") {
        if (!DrawnPicture::CanDraw())
            return;

        Ref<Sprite> sprite = Sprite::Create(TextureOfManyColors(), Recti { 0, 0, 32, 32 });
        sprite->SetPixelsPerUnit(32.0f);
        sprite->AddCollider({ CollisionShape2D::Circle({ 16.0f, 16.0f }, 160.0f), CollisionTags::Trigger });

        Stage stage;
        stage.Add({ -3.0f, 5.0f });
        stage.Area->FindEntity("Thing").GetComponent<SpriteRendererComponent>().Sprite = sprite;
        CHECK(stage.Count() == 0);

        ShapeOutlines::SetEnabled(true);
        const uint32_t lines = stage.CountLines();
        ShapeOutlines::SetEnabled(false);
        CHECK(lines > 0);
    }

    TEST_CASE("The screen overlay is judged by the window") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        stage.Add({ 5.0f, 5.0f });
        stage.Add({ 50.0f, 5.0f });
        for (const char* name : { "Thing", "Thing1" })
            stage.Area->FindEntity(name).AddComponent<ScreenOverlayComponent>();

        CHECK(stage.Count(ViewAround({ 1000.0f, 0.0f }, 5.0f)) == 0);
        CHECK(stage.Count(View, true) == 1);
    }

    TEST_CASE("Text is drawn as soon as one end of it can be seen") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        Entity sign = stage.Area->CreateEntity("Sign");
        auto& text = sign.AddComponent<TextComponent>();
        text.Text = "A long sign over the door of the inn";
        auto& transform = sign.GetComponent<TransformComponent>();

        transform.Translation = { -8.0f, 5.0f, 0.0f };
        const uint32_t letters = stage.Count();
        CHECK(letters > 20);

        transform.Translation = { 11.0f, 5.0f, 0.0f };
        CHECK(stage.Count() == letters);

        transform.Translation = { 5.0f, -50.0f, 0.0f };
        CHECK(stage.Count() == 0);
        transform.Rotation.Z = MATH_PI * 0.5f;
        transform.Scale = { 4.0f, 4.0f, 1.0f };
        CHECK(stage.Count() == letters);
    }

    TEST_CASE("Text that isn't drawn couldn't be seen, however its lines are laid out") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        Entity sign = stage.Area->CreateEntity("Sign");
        auto& text = sign.AddComponent<TextComponent>();
        text.Text = "A long sign over the door\nab";
        auto& transform = sign.GetComponent<TransformComponent>();
        SUBCASE("Left") {}
        SUBCASE("Centered") { text.Align = TextAlign::Center; }
        SUBCASE("Right") { text.Align = TextAlign::Right; }
        SUBCASE("Wrapped") { text.MaxWidth = 6.0f; }
        SUBCASE("Flipped") { transform.Scale.Y = -1.0f; }
        SUBCASE("Negative size") { text.Size = -1.0f; }
        SUBCASE("Flipped and centered") {
            text.Align = TextAlign::Center;
            transform.Scale.Y = -1.0f;
        }

        int left = 0, drawn = 0;
        for (float x = -28.0f; x <= 38.0f; x += 3.0f) {
            for (float y : { -1.5f, 5.0f, 11.5f }) {
                transform.Translation = { x, y, 0.0f };
                if (stage.Count() > 0) {
                    drawn++;
                    continue;
                }

                left++;
                CAPTURE(x);
                CAPTURE(y);
                CHECK(CountPainted(stage, WithEverything(View)) == 0);
            }
        }
        CHECK(left > 0);
        CHECK(drawn > 0);
    }

    TEST_CASE("A line is drawn if it crosses the picture, also with both ends outside") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        TransformComponent& line = stage.Add({});
        stage.Area->FindEntity("Thing").GetComponent<SpriteRendererComponent>().Type = SpriteRendererComponent::RenderType::LINE;
        line.LineCoords = { { -20.0f, 5.0f, 0.0f }, { 20.0f, 6.0f, 0.0f } };
        CHECK(stage.CountLines() == 1);

        line.LineCoords = { { -20.0f, 50.0f, 0.0f }, { 20.0f, 51.0f, 0.0f } };
        CHECK(stage.CountLines() == 0);
    }

    TEST_CASE("A tile that isn't there is reported wherever the camera looks, once") {
        if (!DrawnPicture::CanDraw())
            return;

        Stage stage;
        Ref<TileMap> map = MapOfManyTiles(20, 20);
        stage.AddMap(map, Vec3f(500.0f, 0.0f, 0.0f));

        const ErrorLog log;
        CHECK(stage.Count() == 0);
        CHECK(log.Errors.empty());

        map->SetTile(0, 3, 2, 40);
        stage.Count();
        stage.Count();
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("has tile 40 in column 3 and row 2 of its layer Ground") != std::string::npos);

        map->SetTile(0, 5, 5, 41);
        stage.Count();
        CHECK(log.Errors.size() == 1);
    }
}

#endif
