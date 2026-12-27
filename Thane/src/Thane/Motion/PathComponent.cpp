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
        SetPath(std::move(other.m_Path));
        if (other.m_Entity) {
            m_Entity = other.m_Entity;
            m_Version = other.m_Version;
        }

        return *this;
    }

    // Whoever moves along it sees by the version that it is another one
    void PathComponent::SetPath(Path path) {
        static uint32_t s_LastVersion = 0;

        m_Path = std::move(path);
        m_Path.SetSource({});
        m_Version = ++s_LastVersion;
        m_PathInWorld = Path();
        m_IsPlaced = false;
    }

    const Path& PathComponent::GetPath() const {
        if (!m_Entity.IsValid())
            return m_Path;

        TransformComponent world = m_Entity.GetWorldTransform();
        bool isSamePlace = m_World.Translation == world.Translation && m_World.Rotation == world.Rotation && m_World.Scale == world.Scale;
        if (!m_IsPlaced || !isSamePlace) {
            static uint32_t s_LastPlaced = 0;

            m_PathInWorld.PlaceFrom(m_Path, world);
            m_PathInWorld.SetSource({ m_Entity.GetScene()->GetFieldAnimations(), m_Entity.GetID(), m_Version });
            m_PlacedVersion = ++s_LastPlaced;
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
