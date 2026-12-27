#include <try_it/scene_parts.h>

#include <try_it/controls.h>

using namespace Thane;

namespace Demo {
    Str( Camera );

    static constexpr float ViewHeight = 11.25f;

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

    bool IsIn(const std::string& scene) {
        return Scenes::GetCurrent() && Scenes::GetCurrentName() == scene;
    }

    Column& AddLowColumn(Panel& area) {
        Column& column = area.Add<Column>();
        column.Place = Place::Bottom;
        column.Gap = UsualGap;

        return column;
    }
}
