#include <try_it/scene_parts.h>

#include <try_it/controls.h>

using namespace Thane;

namespace Demo {
    Str( Camera );
    Str( Side   );

    static constexpr float ViewHeight = 11.25f;
    static constexpr float WallThickness = 0.3f;

    static const Vec4f WallColor = { 0.45f, 0.45f, 0.5f, 1.0f };

    void AddCamera(Scene& scene, const Vec4f& background) {
        SceneCamera& view = scene.CreateEntity(Str::Camera).AddComponent<CameraComponent>().Camera;
        view.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        view.SetOrthographic(ViewHeight, -1.0f, 1.0f);
        scene.SetClearColor(background);
    }

    Entity AddBox(Scene& scene, const std::string& name, const Vec3f& place, const Vec4f& color, const Vec3f& size) {
        Entity box = scene.CreateEntity(name);
        box.AddComponent<SpriteRendererComponent>(color);
        box.GetComponent<TransformComponent>().Translation = place;
        box.GetComponent<TransformComponent>().Scale = size;

        return box;
    }

    Entity AddWall(Scene& scene, const std::string& name, const Vec3f& place, const Vec2f& size, float turned) {
        Entity wall = AddBox(scene, name, place, WallColor, { size.X, size.Y, 1.0f });
        wall.GetComponent<TransformComponent>().Rotation.Z = turned;
        wall.GetComponent<SpriteRendererComponent>().SortLayer = -1;
        wall.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -0.5f, -0.5f }, { 1.0f, 1.0f }), CollisionTags::Solid, Str::Side });

        return wall;
    }

    void AddWallsAround(Scene& scene, const Vec2f& size, const Vec2f& middle) {
        const Vec2f half = size * 0.5f;
        AddWall(scene, "Left", { middle.X - half.X, middle.Y, 0.0f }, { WallThickness, size.Y + WallThickness });
        AddWall(scene, "Right", { middle.X + half.X, middle.Y, 0.0f }, { WallThickness, size.Y + WallThickness });
        AddWall(scene, "Top", { middle.X, middle.Y + half.Y, 0.0f }, { size.X, WallThickness });
        AddWall(scene, "Bottom", { middle.X, middle.Y - half.Y, 0.0f }, { size.X, WallThickness });
    }

    void AddMaps(Scene& scene, const std::string& room, const std::vector<std::string>& sets) {
        for (const std::string& set : sets) {
            Entity map = scene.CreateEntity(room + set);
            map.AddComponent<TileMapComponent>(AssetManager::Load<TileMap>(room + set + "TileMap"));
            map.AddComponent<TileMapColliderComponent>();
            map.GetComponent<TransformComponent>().Translation.Y = map.GetComponent<TileMapComponent>().Map.Get()->GetBounds().GetSize().Y;
        }
    }

    bool IsIn(const std::string& scene) {
        return Scenes::GetCurrent() && Scenes::GetCurrentName() == scene;
    }

    // Nobody while another scene is still there, because a switch comes with the next frame
    Entity FindIn(const std::string& scene, const std::string& name) {
        return IsIn(scene) ? Scenes::GetCurrent()->FindEntity(name) : Entity();
    }

    Vec2f FindInWorld(Entity camera, const Vec2f& mouse) {
        const Ref<Window> window = Application::Get()->GetWindow();
        const Vec2f view = camera.GetComponent<CameraComponent>().Camera.GetViewSize();
        const Vec3f middle = camera.GetWorldTransform().Translation;

        return { middle.X + (mouse.X / (float)window->GetWidth() - 0.5f) * view.X, middle.Y + (0.5f - mouse.Y / (float)window->GetHeight()) * view.Y };
    }

    Column& AddLowColumn(Panel& area) {
        Column& column = area.Add<Column>();
        column.Place = Place::Bottom;
        column.Gap = UsualGap;

        return column;
    }
}
