#include "PathComponent.h"

#include <utility>

#include <Storage/FieldsYAML.h>

namespace Thane {
    LogStr( BrokenPoint, "a point isn't a number, so the path has no points" );

    struct SavedPath {
        std::vector<Vec3f> Points;
        bool IsCurved = false;
        bool IsClosed = false;
    };

    void PathComponent::OnAdded(Scene& scene, entt::registry& registry, entt::entity entity) {
        auto& component = registry.get<PathComponent>(entity);
        component.m_Entity = { entity, &scene };
        component.m_IsPlaced = false;
    }

    // It stays with its entity, so the path of another one can be copied to it
    PathComponent& PathComponent::operator=(const PathComponent& other) {
        SetPath(other.m_Path);

        return *this;
    }

    // The registry moves components when one before them is removed. Then the entity comes with it. A copy has no entity
    PathComponent& PathComponent::operator=(PathComponent&& other) noexcept {
        if (other.m_Entity)
            m_Entity = other.m_Entity;

        SetPath(std::move(other.m_Path));

        return *this;
    }

    void PathComponent::SetPath(Path path) {
        m_Path = std::move(path);
        m_PathInWorld = Path();
        m_IsPlaced = false;
    }

    const Path& PathComponent::GetPath() const {
        if (!m_Entity.IsValid())
            return m_Path;

        TransformComponent world = m_Entity.GetWorldTransform();
        bool isSamePlace = m_World.Translation == world.Translation && m_World.Rotation == world.Rotation && m_World.Scale == world.Scale;
        if (!m_IsPlaced || !isSamePlace) {
            m_PathInWorld.PlaceFrom(m_Path, world);
            m_World = world;
            m_IsPlaced = true;
        }

        return m_PathInWorld;
    }

    void PathComponent::Save(YAML::Node& data) const {
        data = SaveValue(SavedPath { m_Path.GetPoints(), m_Path.IsCurved(), m_Path.IsClosed() });
    }

    void PathComponent::Load(const YAML::Node& data) {
        SavedPath saved;
        LoadValue(data, saved);

        if (!Path::AreNumbers(saved.Points))
            throw YAML::Exception(data.Mark(), LogStr::BrokenPoint);

        SetPath(Path(saved.Points, { .IsCurved = saved.IsCurved, .IsClosed = saved.IsClosed }));
    }
}
