#include <doctest/doctest.h>

#include <Thane.h>

#include "warning_log.h"

using namespace Thane;

namespace {
    const Vec2f s_View(16.0f, 9.0f);
    constexpr float Frame = 0.1f;

    struct Stage {
        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());
        Entity Hero = World->CreateEntity("Hero");
        Entity Camera = World->CreateEntity("Camera");
        CameraFollowComponent2D& Follow = Camera.AddComponent<CameraFollowComponent2D>(Hero);

        Vec2f MoveHero(const Vec2f& position, const Vec2f& view = s_View) {
            Hero.GetComponent<TransformComponent>().Translation = { position.X, position.Y, 0.0f };
            Follow.MoveCamera(Camera, view, Frame);

            Vec3f camera = Camera.GetComponent<TransformComponent>().Translation;
            return { camera.X, camera.Y };
        }

        Entity AddMap(const Vec2f& corner, uint32_t width, uint32_t height) {
            Entity ground = World->CreateEntity("Ground");
            ground.GetComponent<TransformComponent>().Translation = { corner.X, corner.Y, 0.0f };
            ground.AddComponent<TileMapComponent>(AssetRef<TileMap>(CreateRef<TileMap>(CreateRef<TileSet>(Ref<TextureAsset>(), 16, 16), width, height, 1.0f)));
            return ground;
        }
    };
}

TEST_SUITE("Camera follow") {
    TEST_CASE("It is on the target, and keeps its own depth") {
        Stage stage;
        stage.Camera.GetComponent<TransformComponent>().Translation.Z = 5.0f;

        CHECK(stage.MoveHero({ 3.0f, 2.0f }) == Vec2f(3.0f, 2.0f));
        CHECK(stage.MoveHero({ 4.0f, 1.0f }) == Vec2f(4.0f, 1.0f));
        CHECK(stage.Camera.GetComponent<TransformComponent>().Translation.Z == 5.0f);
    }

    TEST_CASE("In the dead zone the target moves alone, past it the camera comes along") {
        Stage stage;
        stage.Follow.DeadZone = { 2.0f, 1.0f };
        stage.MoveHero({ 0.0f, 0.0f });

        CHECK(stage.MoveHero({ 2.0f, -1.0f }) == Vec2f(0.0f, 0.0f));
        CHECK(stage.MoveHero({ 3.0f, -3.0f }) == Vec2f(1.0f, -2.0f));
        CHECK(stage.MoveHero({ 1.0f, -2.0f }) == Vec2f(1.0f, -2.0f));
    }

    TEST_CASE("Smoothing is the time for half of the way, at any frame rate") {
        Stage stage;
        stage.MoveHero({ 0.0f, 0.0f });

        SUBCASE("One frame") {
            stage.Follow.Smoothing = Frame;
            CHECK(stage.MoveHero({ 4.0f, 0.0f }).X == doctest::Approx(2.0f));
        }

        SUBCASE("Two frames") {
            stage.Follow.Smoothing = Frame * 2.0f;
            stage.MoveHero({ 4.0f, 0.0f });
            CHECK(stage.MoveHero({ 4.0f, 0.0f }).X == doctest::Approx(2.0f));
        }
    }

    TEST_CASE("The view stays inside the bounds, and in the middle of smaller ones") {
        Stage stage;
        stage.Follow.Bounds = AABB2D { { -20.0f, 0.0f }, { 20.0f, 6.0f } };

        CHECK(stage.MoveHero({ -19.0f, 1.0f }) == Vec2f(-12.0f, 3.0f));
        CHECK(stage.MoveHero({ -15.0f, 5.0f }) == Vec2f(-12.0f, 3.0f));
        CHECK(stage.MoveHero({ -11.0f, 5.0f }) == Vec2f(-11.0f, 3.0f));
        CHECK(stage.MoveHero({ -11.0f, 5.0f }, { 24.0f, 13.5f }) == Vec2f(-8.0f, 3.0f));
    }

    TEST_CASE("The view stays on the map when asked to, wherever the map is") {
        Stage stage;
        Entity ground = stage.AddMap({ -20.0f, 10.0f }, 40, 20);
        CHECK(stage.MoveHero({ -30.0f, 0.0f }) == Vec2f(-30.0f, 0.0f));

        stage.Follow.StaysOnMap = true;
        CHECK(stage.MoveHero({ -30.0f, 0.0f }) == Vec2f(-12.0f, 0.0f));
        CHECK(stage.MoveHero({ 30.0f, 20.0f }) == Vec2f(12.0f, 5.5f));

        ground.GetComponent<TransformComponent>().Translation.X = 0.0f;
        ground.GetComponent<TransformComponent>().Scale = { 2.0f, 2.0f, 1.0f };
        CHECK(stage.MoveHero({ -30.0f, 0.0f }) == Vec2f(8.0f, 0.0f));
        CHECK(stage.MoveHero({ 90.0f, 0.0f }) == Vec2f(72.0f, 0.0f));
    }

    TEST_CASE("The view stays on a map that is turned") {
        Stage stage;
        stage.Follow.StaysOnMap = true;
        stage.AddMap({ 0.0f, 0.0f }, 40, 20).GetComponent<TransformComponent>().Rotation.Z = MATH_PI * 0.5f;

        Vec2f low = stage.MoveHero({ -90.0f, -90.0f }), high = stage.MoveHero({ 90.0f, 90.0f });
        CHECK(low.X == doctest::Approx(8.0f));
        CHECK(low.Y == doctest::Approx(4.5f));
        CHECK(high.X == doctest::Approx(12.0f));
        CHECK(high.Y == doctest::Approx(35.5f));
    }

    TEST_CASE("Several maps count as one, except those on the screen") {
        Stage stage;
        stage.Follow.StaysOnMap = true;
        stage.AddMap({ -20.0f, 10.0f }, 20, 20);
        stage.AddMap({ 0.0f, 10.0f }, 30, 20);

        Entity menu = stage.World->CreateEntity("Menu");
        menu.AddComponent<ScreenOverlayComponent>();
        stage.AddMap({ -500.0f, 500.0f }, 1000, 1000).SetParent(menu);

        CHECK(stage.MoveHero({ -30.0f, 0.0f }) == Vec2f(-12.0f, 0.0f));
        CHECK(stage.MoveHero({ 40.0f, 0.0f }) == Vec2f(22.0f, 0.0f));
    }

    TEST_CASE("Bounds count before the map") {
        Stage stage;
        stage.Follow.StaysOnMap = true;
        stage.Follow.Bounds = AABB2D { { -100.0f, -100.0f }, { 100.0f, 100.0f } };
        stage.AddMap({ -20.0f, 10.0f }, 40, 20);

        CHECK(stage.MoveHero({ -30.0f, 0.0f }) == Vec2f(-30.0f, 0.0f));
    }

    TEST_CASE("Without a map it follows freely, and says so once") {
        Stage stage;
        stage.Follow.StaysOnMap = true;

        WarningLog log;
        CHECK(stage.MoveHero({ -30.0f, 0.0f }) == Vec2f(-30.0f, 0.0f));
        stage.MoveHero({ -31.0f, 0.0f });
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Camera should stay on the map") != std::string::npos);
    }

    TEST_CASE("It jumps instead of gliding") {
        Stage stage;
        stage.Follow.Smoothing = 1.0f;
        CHECK(stage.MoveHero({ 5.0f, 0.0f }) == Vec2f(5.0f, 0.0f));

        SUBCASE("When the target moves half a view at once") {
            CHECK(stage.MoveHero({ 14.0f, 0.0f }) == Vec2f(14.0f, 0.0f));
        }

        SUBCASE("Not when the jump distance is longer") {
            stage.Follow.JumpDistance = 1.0f;
            CHECK(stage.MoveHero({ 14.0f, 0.0f }).X < 6.0f);
        }

        SUBCASE("When asked to") {
            stage.Follow.JumpToTarget();
            CHECK(stage.MoveHero({ 6.0f, 0.0f }) == Vec2f(6.0f, 0.0f));
            CHECK(stage.MoveHero({ 7.0f, 0.0f }).X < 6.5f);
        }
    }

    TEST_CASE("It glides to a new target, however far away") {
        Stage stage;
        stage.Follow.Smoothing = Frame;
        stage.MoveHero({ 0.0f, 0.0f });

        stage.Follow.Target = stage.Hero = stage.World->CreateEntity("Castle");
        CHECK(stage.MoveHero({ 100.0f, 0.0f }).X == doctest::Approx(50.0f));
    }

    TEST_CASE("Without a target it stays where it is") {
        Stage stage;
        stage.MoveHero({ 3.0f, 2.0f });
        stage.World->RemoveEntity(stage.Hero);

        stage.Follow.MoveCamera(stage.Camera, s_View, Frame);
        CHECK(stage.Camera.GetComponent<TransformComponent>().Translation.X == 3.0f);
    }

    TEST_CASE("With a parent it follows nothing") {
        Stage stage;
        stage.Camera.SetParent(stage.World->CreateEntity("Crane"));

        CHECK(stage.MoveHero({ 3.0f, 2.0f }) == Vec2f(0.0f, 0.0f));
    }

    TEST_CASE("A perspective camera follows too") {
        Stage stage;
        SceneCamera camera(2.0f);
        CHECK(camera.GetViewSize() == Vec2f(20.0f, 10.0f));

        camera.SetPerspective(60.0f, 0.1f, 100.0f);
        CHECK(stage.MoveHero({ 3.0f, 2.0f }, camera.GetViewSize()) == Vec2f(3.0f, 2.0f));
        CHECK(stage.MoveHero({ 4.0f, 2.0f }, camera.GetViewSize()) == Vec2f(4.0f, 2.0f));
    }
}
