#pragma once

#include <string>
#include <vector>

#include <Thane.h>

namespace Demo {
    inline const Thane::Vec4f RoomColor = { 0.05f, 0.07f, 0.11f, 1.0f };
    inline const Thane::Vec4f RedColor = { 0.9f, 0.3f, 0.25f, 1.0f };
    inline const Thane::Vec4f GreenColor = { 0.35f, 0.8f, 0.4f, 1.0f };
    inline const Thane::Vec4f BlueColor = { 0.35f, 0.55f, 0.95f, 1.0f };

    void AddCamera(Thane::Scene& scene, const Thane::Vec4f& background);
    Thane::Entity AddBox(Thane::Scene& scene, const std::string& name, const Thane::Vec3f& place, const Thane::Vec4f& color, const Thane::Vec3f& size = { 0.8f, 0.8f, 1.0f });
    Thane::Entity AddWall(Thane::Scene& scene, const std::string& name, const Thane::Vec3f& place, const Thane::Vec2f& size, float turned = 0.0f);
    void AddWallsAround(Thane::Scene& scene, const Thane::Vec2f& size, const Thane::Vec2f& middle = {});
    void AddMaps(Thane::Scene& scene, const std::string& room, const std::vector<std::string>& sets);

    bool IsIn(const std::string& scene);
    Thane::Entity FindIn(const std::string& scene, const std::string& name);

    Thane::Vec2f FindInWorld(Thane::Entity camera, const Thane::Vec2f& mouse);

    Thane::Column& AddLowColumn(Thane::Panel& area);
}
