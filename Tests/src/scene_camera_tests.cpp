#include <doctest/doctest.h>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

Str( Hero     );
Str( Cutscene );
Str( Minimap  );

namespace {
    struct ThreeCameras {
        Thane::Scene Scene { RenderPassSpecification() };
        Entity Hero = AddCamera(Str::Hero);
        Entity Cutscene = AddCamera(Str::Cutscene);
        Entity Minimap = AddCamera(Str::Minimap);

        Entity AddCamera(const std::string& name) {
            Entity entity = Scene.CreateEntity(name);
            entity.AddComponent<CameraComponent>();

            return entity;
        }
    };
}

TEST_SUITE("Scene camera") {
    TEST_CASE("Its corner is rounded to a whole pixel") {
        SceneCamera camera;
        camera.SetOrthographic(10.0f, -1.0f, 1.0f);

        SUBCASE("Even size") {
            camera.SetViewportSize(200, 100);
            CHECK(camera.RoundToPixels({ 1.04f, -2.06f }).X == doctest::Approx(1.0f));
            CHECK(camera.RoundToPixels({ 1.04f, -2.06f }).Y == doctest::Approx(-2.1f));
        }

        SUBCASE("Odd size: the middle is half a pixel off") {
            camera.SetViewportSize(201, 100);
            CHECK(camera.RoundToPixels({ 0.04f, 0.0f }).X == doctest::Approx(0.05f));
        }

        SUBCASE("The real pixels of a screen at 150 %") {
            camera.SetViewportSize(1280, 720);
            const float pixel = camera.GetViewSize().X / 1920.0f;
            CHECK(camera.RoundToPixels({ 1.1f * pixel, 0.0f }, { 1920.0f, 1080.0f }).X == doctest::Approx(pixel));
        }
    }

    TEST_CASE("Without a fixed view size nothing is rounded") {
        SceneCamera camera;
        CHECK(camera.RoundToPixels({ 1.04f, 2.06f }) == Vec2f(1.04f, 2.06f));

        camera.SetViewportSize(200, 100);
        camera.SetPerspective(60.0f, 0.1f, 100.0f);
        CHECK(camera.RoundToPixels({ 1.04f, 2.06f }) == Vec2f(1.04f, 2.06f));
    }
}

TEST_SUITE("Main camera") {
    TEST_CASE("The first camera is the main one, and later ones don't take its place") {
        ThreeCameras game;
        CHECK(game.Scene.GetMainCamera() == game.Hero);

        game.Scene.OnPlay();
        game.AddCamera("Late");
        game.Scene.OnUpdateRuntime(0.1f);
        CHECK(game.Scene.GetMainCamera() == game.Hero);
    }

    TEST_CASE("The chosen camera stays the main one") {
        ThreeCameras game;
        game.Scene.SetMainCamera(game.Cutscene);
        game.Scene.OnPlay();
        game.Scene.OnUpdateRuntime(0.1f);
        CHECK(game.Scene.GetMainCamera() == game.Cutscene);
    }

    TEST_CASE("When the main camera is gone, the oldest one left takes over") {
        ThreeCameras game;
        game.Scene.SetMainCamera(game.Minimap);

        SUBCASE("The entity is removed") { game.Scene.RemoveEntity(game.Minimap); }
        SUBCASE("The component is removed") { game.Minimap.RemoveComponent<CameraComponent>(); }

        CHECK(game.Scene.GetMainCamera() == game.Hero);

        game.AddCamera("Late");
        game.Scene.RemoveEntity(game.Hero);
        CHECK(game.Scene.GetMainCamera() == game.Cutscene);
    }

    TEST_CASE("Removing another camera changes nothing") {
        ThreeCameras game;
        game.Scene.SetMainCamera(game.Minimap);
        game.Scene.RemoveEntity(game.Hero);
        CHECK(game.Scene.GetMainCamera() == game.Minimap);
    }

    TEST_CASE("Without a camera there is no main one, until the next is added") {
        Scene scene { RenderPassSpecification() };
        CHECK_FALSE(scene.GetMainCamera());

        Entity camera = scene.CreateEntity(Str::Hero);
        camera.AddComponent<CameraComponent>();
        scene.RemoveEntity(camera);
        CHECK_FALSE(scene.GetMainCamera());

        Entity next = scene.CreateEntity(Str::Cutscene);
        next.AddComponent<CameraComponent>();
        CHECK(scene.GetMainCamera() == next);
    }

    TEST_CASE("A scene that needs a camera and has none says so once") {
        WarningLog log;
        Scene scene { RenderPassSpecification() };
        Entity parent = scene.CreateEntity("Parent");
        Entity shown = scene.CreateEntity("Shown");
        shown.SetParent(parent);

        SUBCASE("A sprite") { shown.AddComponent<SpriteRendererComponent>(); }
        SUBCASE("A map")    { shown.AddComponent<TileMapComponent>(CreateRef<TileMap>()); }
        SUBCASE("A text")   { shown.AddComponent<TextComponent>("Hello"); }
        SUBCASE("A mesh")   { shown.AddComponent<MeshComponent>(); }

        SUBCASE("A scene that begins paused") {
            shown.AddComponent<SpriteRendererComponent>();
            scene.SetPaused(true);
        }

        scene.SetName("Meadow");
        scene.OnUpdateRuntime(0.1f);
        scene.OnUpdateRuntime(0.1f);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings.front().find("Meadow has no camera") != std::string::npos);
    }

    TEST_CASE("A scene that needs no camera says nothing") {
        WarningLog log;
        Scene scene { RenderPassSpecification() };
        scene.CreateEntity("Logic");

        SUBCASE("A menu on the screen overlay") {
            Entity menu = scene.CreateEntity("Menu");
            menu.AddComponent<ScreenOverlayComponent>();
            Entity title = scene.CreateEntity("Title");
            title.AddComponent<TextComponent>("Hello");
            title.SetParent(menu);
        }

        SUBCASE("With a camera") {
            scene.CreateEntity("Tree").AddComponent<SpriteRendererComponent>();
            scene.CreateEntity(Str::Hero).AddComponent<CameraComponent>();
        }

        scene.OnUpdateRuntime(0.1f);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("What can't be the main camera is refused") {
        ThreeCameras game;
        ThreeCameras other;
        ErrorLog log;

        std::string problem;

        SUBCASE("Without a camera") {
            game.Scene.SetMainCamera(game.Scene.CreateEntity("Tree"));
            problem = "Tree can't be the main camera, because it has no CameraComponent";
        }

        SUBCASE("No entity") {
            game.Scene.SetMainCamera({});
            problem = "empty or was removed";
        }

        SUBCASE("From another scene") {
            game.Scene.SetMainCamera(other.Cutscene);
            problem = "Cutscene can't be the main camera, because it is in another scene";
        }

        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors.front().find(problem) != std::string::npos);
        CHECK(game.Scene.GetMainCamera() == game.Hero);
    }
}
