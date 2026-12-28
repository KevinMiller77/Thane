#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <Math/Math.h>
#include <Physics/PlacedShape2D.h>
#include <Physics/ShapeGrid2D.h>
#include <Scene/Components.h>

namespace Thane {
    class PlacedShapes2D {
    public:
        explicit PlacedShapes2D(Scene& scene)
            : m_Scene(scene) {}

        void TakePassedPictures();
        void Refresh();
        void RefreshCollider(Entity entity);
        void FinishStep();
        void Clear();

        const PlacedShape2D& Get(uint32_t id) const { return m_Shapes.at(id); }
        std::vector<const PlacedShape2D*> FindNear(const AABB2D& area) const;

        std::vector<uint32_t> GetMoving() const;
        std::vector<uint32_t> GetArrived() const;

        static bool IsMoving(Entity owner);
        static Entity FindOwner(Entity part);

    private:
        struct ShapeSource {
            uint32_t ColliderVersion = 0;

            FlippedPicture Shown;
            std::vector<FlippedPicture> Passed;
            bool FlipY = false;

            Ref<TileMap> Map;
            TileMapColliderComponent MapCollider;

            uint64_t AssetVersions = 0;

            bool operator==(const ShapeSource& other) const = default;
        };

        struct PlacedCollider {
            Entity Owner;
            Entity Part;
            Vec2f OwnerPosition;
            Vec2f SteppedPosition;
            uint32_t TeleportsInARow = 0;

            ShapeSource Source;
            TransformComponent World;

            std::vector<uint32_t> Shapes;
            std::vector<PlacedShape2D> GoneSinceStep;

            bool HasTeleported() const { return OwnerPosition != SteppedPosition; }
        };

        struct SplitShape {
            std::string Name;
            std::string Tag;

            std::vector<ConvexShape2D> Pieces;
            size_t EarliestPieces = 0;
            size_t PassedPieces = 0;
        };

        template<typename T>
        void RefreshAll();

        void RemoveGoneColliders();
        void RemoveShapes(PlacedCollider& collider);

        void ReadShapes(Entity entity, PlacedCollider& collider);
        static std::vector<SplitShape> JoinDrawnShapesByNameAndTag(const ShapeSource& source);
        void AddShape(const PlacedCollider& collider, const SplitShape& added, std::vector<PlacedShape2D>& shapes);
        void AddTiles(const PlacedCollider& collider, std::vector<PlacedShape2D>& shapes);
        void AddMapEdge(const PlacedCollider& collider, std::vector<PlacedShape2D>& shapes);
        std::optional<PlacedShape2D> FindOrCreate(const PlacedCollider& collider, const std::string& name, const std::string& tag, const std::vector<PlacedShape2D>& taken);

        ShapeSource GetSource(Entity entity) const;

        void Add(const PlacedShape2D& shape);
        void Remove(uint32_t id);

        Scene& m_Scene;

        std::unordered_map<entt::entity, PlacedCollider> m_Colliders;
        std::unordered_map<uint32_t, PlacedShape2D> m_Shapes;
        std::unordered_map<entt::entity, std::vector<FlippedPicture>> m_PassedInStep;

        uint32_t m_LastID = 0;
        uint32_t m_LastSteppedID = 0;

        ShapeGrid2D m_Grid;
    };
}
