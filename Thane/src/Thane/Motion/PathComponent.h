#pragma once

#include <entt/entt.hpp>

#include <Core/ThaneInternal.h>
#include <Motion/Path.h>
#include <Scene/Components.h>
#include <Scene/Entity.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class PathComponent {
    public:
        PathComponent() = default;
        PathComponent(const Path& path) : m_Path(path) {}

        PathComponent(const PathComponent& other) : m_Path(other.m_Path) {}
        PathComponent(PathComponent&& other) noexcept = default;

        PathComponent& operator=(const PathComponent& other);
        PathComponent& operator=(PathComponent&& other) noexcept;

        const Path& GetPath() const;

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    THANE_INTERNAL:
        static void OnAdded(Scene& scene, entt::registry& registry, entt::entity entity);

        const Path& GetPathFromEntity() const { return m_Path; }

    private:
        void SetPath(Path path);

        Entity m_Entity;
        Path m_Path;

        mutable Path m_PathInWorld;
        mutable TransformComponent m_World;
        mutable bool m_IsPlaced = false;
    };
}
