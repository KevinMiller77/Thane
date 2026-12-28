#include "PlacedShapes2D.h"

#include <algorithm>
#include <optional>
#include <set>

#include <Physics/CollisionTags.h>
#include <Physics/TileMapEdge.h>
#include <Motion/EntityMoves.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Edge );

    static constexpr uint32_t s_SuspiciousTeleports = 60;

    static bool IsSamePlace(const TransformComponent& first, const TransformComponent& second) {
        return first.Translation == second.Translation && first.Rotation == second.Rotation && first.Scale == second.Scale;
    }

    static bool HasID(const std::vector<PlacedShape2D>& shapes, uint32_t id) {
        return std::any_of(shapes.begin(), shapes.end(), [&](const PlacedShape2D& shape) { return shape.ID == id; });
    }

    struct ShownSprite {
        FlippedPicture Flipped;
        bool FlipY = false;
    };

    // The animator is asked itself, because it gives its picture to the renderer only once per frame
    static ShownSprite GetShownSprite(Entity entity) {
        if (!entity.HasComponent<SpriteRendererComponent>())
            return {};

        const auto& renderer = entity.GetComponent<SpriteRendererComponent>();
        ShownSprite shown { { renderer.Sprite.Get(), renderer.FlipX }, renderer.FlipY };

        Ref<AnimInstance> animator = entity.HasComponent<SpriteAnimatorComponent>() ? entity.GetComponent<SpriteAnimatorComponent>().Animator : nullptr;
        if (!animator)
            return shown;

        if (Ref<Sprite> picture = animator->GetSprite())
            shown.Flipped.Picture = picture;
        shown.Flipped.FlipX = animator->IsFlippedX();

        return shown;
    }

    static void ReportMissingPicture(Entity entity) {
        if (entity.HasComponent<SpriteColliderComponent>() && !GetShownSprite(entity).Flipped.Picture)
            LOG_WRN("[Physics] %s has a sprite collider but shows no sprite\n", entity.GetName().c_str());

        if (entity.HasComponent<TileMapColliderComponent>() && !(entity.HasComponent<TileMapComponent>() && entity.GetComponent<TileMapComponent>().Map.Get()))
            LOG_WRN("[Physics] %s has a tile map collider but no map\n", entity.GetName().c_str());
    }

    bool PlacedShapes2D::IsMoving(Entity owner) {
        return owner.HasComponent<MoverComponent2D>() && owner.HasComponent<RootEntityComponent>();
    }

    Entity PlacedShapes2D::FindOwner(Entity part) {
        for (Entity entity = part; entity; entity = entity.GetParent()) {
            if (IsMoving(entity))
                return entity;
        }

        return part;
    }

    static bool HasCollider(Entity entity) {
        return entity.HasComponent<ColliderComponent2D>() || entity.HasComponent<SpriteColliderComponent>() || entity.HasComponent<TileMapColliderComponent>();
    }

    // They count until FinishStep, so a hit doesn't depend on how fast the computer is
    void PlacedShapes2D::TakePassedPictures() {
        for (auto handle : m_Scene.GetView<SpriteAnimatorComponent>()) {
            const Ref<AnimInstance>& animator = Entity(handle, &m_Scene).GetComponent<SpriteAnimatorComponent>().Animator;
            if (!animator)
                continue;

            std::vector<FlippedPicture> passed = animator->TakePassedPictures();
            if (!passed.empty())
                m_PassedInStep[handle] = std::move(passed);
        }
    }

    void PlacedShapes2D::Refresh() {
        RemoveGoneColliders();

        RefreshAll<ColliderComponent2D>();
        RefreshAll<SpriteColliderComponent>();
        RefreshAll<TileMapColliderComponent>();
    }

    template<typename T>
    void PlacedShapes2D::RefreshAll() {
        auto colliders = m_Scene.GetView<T>();
        for (auto entity = colliders.rbegin(); entity != colliders.rend(); ++entity)
            RefreshCollider({ *entity, &m_Scene });
    }

    void PlacedShapes2D::FinishStep() {
        std::erase_if(m_Colliders, [&](const auto& collider) { return !HasCollider({ collider.first, &m_Scene }); });

        const auto isMovedByEngine = [&](const Entity& owner) { return m_Scene.GetFieldAnimations()->IsMoving(owner) || m_Scene.GetEntityMoves().IsMoving(owner); };
        for (auto& [entity, collider] : m_Colliders) {
            const bool isTeleport = collider.HasTeleported() && !IsMoving(collider.Owner) && !isMovedByEngine(collider.Owner);
            collider.TeleportsInARow = isTeleport ? collider.TeleportsInARow + 1 : 0;
            collider.SteppedPosition = collider.OwnerPosition;
            collider.GoneSinceStep.clear();

            if (collider.TeleportsInARow == s_SuspiciousTeleports)
                LOG_WRN("[Physics] %s is moved by a script every step. Give it a mover, or it only teleports and stops for nothing\n", collider.Owner.GetName().c_str());
        }

        m_PassedInStep.clear();
        m_LastSteppedID = m_LastID;
    }

    void PlacedShapes2D::Clear() {
        m_Colliders.clear();
        m_Shapes.clear();
        m_Grid = {};

        TakePassedPictures();
        m_PassedInStep.clear();
    }

    std::vector<const PlacedShape2D*> PlacedShapes2D::FindNear(const AABB2D& area) const {
        std::vector<const PlacedShape2D*> found;
        for (uint32_t id : m_Grid.FindNear(area)) {
            const PlacedShape2D& shape = m_Shapes.at(id);
            if (shape.Bounds.Overlaps(area))
                found.push_back(&shape);
        }

        return found;
    }

    std::vector<uint32_t> PlacedShapes2D::GetMoving() const {
        std::vector<uint32_t> moving;
        for (const auto& [entity, collider] : m_Colliders) {
            if (IsMoving(collider.Owner))
                moving.insert(moving.end(), collider.Shapes.begin(), collider.Shapes.end());
        }
        std::sort(moving.begin(), moving.end());

        return moving;
    }

    std::vector<uint32_t> PlacedShapes2D::GetArrived() const {
        std::vector<uint32_t> arrived;
        for (const auto& [entity, collider] : m_Colliders) {
            for (uint32_t id : collider.Shapes) {
                if (collider.HasTeleported() || id > m_LastSteppedID)
                    arrived.push_back(id);
            }
        }

        return arrived;
    }

    // An entity that only lost its component stays until the next step, because the component can be back by then
    void PlacedShapes2D::RemoveGoneColliders() {
        for (auto collider = m_Colliders.begin(); collider != m_Colliders.end();) {
            Entity entity(collider->first, &m_Scene);
            if (!entity.IsValid()) {
                RemoveShapes(collider->second);
                collider = m_Colliders.erase(collider);
                continue;
            }

            if (!HasCollider(entity))
                RefreshCollider(entity);
            ++collider;
        }
    }

    void PlacedShapes2D::RefreshCollider(Entity entity) {
        PlacedCollider& collider = m_Colliders[entity];
        TransformComponent world = entity.GetWorldTransform();

        Entity owner = FindOwner(entity);
        if (collider.Owner != owner) {
            RemoveShapes(collider);
            collider.Owner = owner;
            collider.Part = entity;
            collider.Source = {};
            ReportMissingPicture(entity);
        }

        Vec3f position = owner == entity ? world.Translation : owner.GetComponent<TransformComponent>().Translation;
        collider.OwnerPosition = { position.X, position.Y };

        ShapeSource source = GetSource(entity);
        bool hasSameShapes = collider.Source == source;
        if (hasSameShapes && IsSamePlace(collider.World, world))
            return;

        collider.World = world;
        if (!hasSameShapes) {
            collider.Source = source;
            ReadShapes(entity, collider);
            return;
        }

        for (uint32_t id : collider.Shapes) {
            PlacedShape2D& shape = m_Shapes.at(id);
            AABB2D before = shape.Bounds;
            shape.Place(world);
            m_Grid.Move(id, before, shape.Bounds);
        }
    }

    // Versions only go up, so for the same pictures and tiles their sum is the same only if none of them has changed. The map isn't in it, because its tiles are read where they are
    PlacedShapes2D::ShapeSource PlacedShapes2D::GetSource(Entity entity) const {
        ShapeSource source;
        if (entity.HasComponent<ColliderComponent2D>())
            source.ColliderVersion = entity.GetComponent<ColliderComponent2D>().GetVersion();

        if (entity.HasComponent<SpriteColliderComponent>() && entity.GetComponent<SpriteColliderComponent>().Enabled) {
            ShownSprite shown = GetShownSprite(entity);
            source.Shown = shown.Flipped;
            source.FlipY = shown.FlipY;

            auto passed = m_PassedInStep.find(entity);
            if (passed != m_PassedInStep.end())
                source.Passed = passed->second;

            if (source.Shown.Picture)
                source.AssetVersions += source.Shown.Picture->GetVersion();
            for (const FlippedPicture& picture : source.Passed)
                source.AssetVersions += picture.Picture->GetVersion();
        }

        if (entity.HasComponent<TileMapColliderComponent>() && entity.GetComponent<TileMapColliderComponent>().Enabled && entity.HasComponent<TileMapComponent>()) {
            source.Map = entity.GetComponent<TileMapComponent>().Map.Get();
            source.MapCollider = entity.GetComponent<TileMapColliderComponent>();
            if (source.Map && source.Map->GetTileSet())
                source.AssetVersions += source.Map->GetTileSet()->GetVersion();
        }

        return source;
    }

    static Collider2D GetInWorldUnits(const Collider2D& drawn, const Sprite& sprite, bool flipX, bool flipY) {
        Collider2D collider = drawn;
        collider.Shape.Radius /= sprite.GetPixelsPerUnit();
        for (Vec2f& point : collider.Shape.Points)
            point = sprite.GetPixelFromPivot(point, flipX, flipY);

        return collider;
    }

    std::vector<PlacedShapes2D::SplitShape> PlacedShapes2D::JoinDrawnShapesByNameAndTag(const ShapeSource& source) {
        std::vector<FlippedPicture> pictures = source.Passed;
        if (source.Shown.Picture)
            pictures.push_back(source.Shown);

        std::vector<SplitShape> shapes;
        for (size_t i = 0; i < pictures.size(); i++) {
            const auto& [picture, flipX] = pictures[i];
            for (const Collider2D& drawn : picture->GetColliders()) {
                if (!drawn.Enabled)
                    continue;

                auto shape = std::find_if(shapes.begin(), shapes.end(), [&](const SplitShape& other) { return other.Name == drawn.Name && other.Tag == drawn.Tag; });
                bool isNew = shape == shapes.end();
                if (isNew)
                    shape = shapes.insert(shape, { drawn.Name, drawn.Tag });

                for (const ConvexShape2D& piece : ConvexShape2D::Split(GetInWorldUnits(drawn, *picture, flipX, source.FlipY).Shape))
                    shape->Pieces.push_back(piece);

                if (isNew)
                    shape->EarliestPieces = shape->Pieces.size();
                if (i < source.Passed.size())
                    shape->PassedPieces = shape->Pieces.size();
            }
        }

        return shapes;
    }

    void PlacedShapes2D::ReadShapes(Entity entity, PlacedCollider& collider) {
        std::vector<PlacedShape2D> shapes;
        if (entity.HasComponent<ColliderComponent2D>()) {
            for (const Collider2D& own : entity.GetComponent<ColliderComponent2D>().GetColliders()) {
                if (own.Enabled)
                    AddShape(collider, { own.Name, own.Tag, ConvexShape2D::Split(own.Shape) }, shapes);
            }
        }

        const ShapeSource& source = collider.Source;
        for (const SplitShape& drawn : JoinDrawnShapesByNameAndTag(source))
            AddShape(collider, drawn, shapes);

        if (source.Map && source.Map->GetTileSet())
            AddTiles(collider, shapes);

        if (source.Map && !source.MapCollider.EdgeTag.empty())
            AddMapEdge(collider, shapes);

        RemoveShapes(collider);
        std::erase_if(collider.GoneSinceStep, [&](const PlacedShape2D& gone) { return HasID(shapes, gone.ID); });

        for (const PlacedShape2D& shape : shapes) {
            Add(shape);
            collider.Shapes.push_back(shape.ID);
        }
    }

    void PlacedShapes2D::AddShape(const PlacedCollider& collider, const SplitShape& added, std::vector<PlacedShape2D>& shapes) {
        std::optional<PlacedShape2D> shape = FindOrCreate(collider, added.Name, added.Tag, shapes);
        if (!shape)
            return;

        shape->LocalPieces = added.Pieces;
        shape->EarliestPieces = added.EarliestPieces;
        shape->PassedPieces = added.PassedPieces;
        shape->Place(collider.World);
        shapes.push_back(*shape);
    }

    void PlacedShapes2D::AddTiles(const PlacedCollider& collider, std::vector<PlacedShape2D>& shapes) {
        const Ref<TileMap>& map = collider.Source.Map;

        std::set<std::string> tags;
        for (uint32_t tile : map->GetTileSet()->GetTilesWithColliders()) {
            for (const Collider2D& drawn : map->GetTileSet()->GetColliders(tile)) {
                if (drawn.Enabled)
                    tags.insert(drawn.Tag);
            }
        }

        for (const std::string& tag : tags) {
            std::optional<PlacedShape2D> shape = FindOrCreate(collider, tag, tag, shapes);
            if (!shape)
                continue;

            shape->Tiles = CreateRef<TileShapes2D>(map, tag);
            shape->Place(collider.World);
            shapes.push_back(*shape);
        }
    }

    void PlacedShapes2D::AddMapEdge(const PlacedCollider& collider, std::vector<PlacedShape2D>& shapes) {
        const TileMapColliderComponent& settings = collider.Source.MapCollider;
        std::vector<CollisionShape2D> walls = GetEdgeWalls(*collider.Source.Map, settings);
        if (walls.empty()) {
            LOG_ERR("[Physics] The edge insets of %s leave no room on its map, so it has no edge\n", collider.Part.GetName().c_str());
            return;
        }

        std::optional<PlacedShape2D> shape = FindOrCreate(collider, Str::Edge, settings.EdgeTag, shapes);
        if (!shape)
            return;

        for (const CollisionShape2D& wall : walls) {
            for (const ConvexShape2D& piece : ConvexShape2D::Split(wall))
                shape->LocalPieces.push_back(piece);
        }

        shape->Place(collider.World);
        shapes.push_back(*shape);
    }

    // One that a query between two steps found gone is still the same shape if it is back in the step
    std::optional<PlacedShape2D> PlacedShapes2D::FindOrCreate(const PlacedCollider& collider, const std::string& name, const std::string& tag, const std::vector<PlacedShape2D>& taken) {
        std::optional<uint32_t> index = CollisionTags::GetCurrent().FindOrReport(tag, collider.Part.GetName());
        if (!index)
            return std::nullopt;

        const PlacedShape2D* oldest = nullptr;
        auto keepOldest = [&](const PlacedShape2D& existing) {
            bool isSame = existing.Owner == collider.Owner && existing.Name == name && existing.Tag == *index;
            if (isSame && !HasID(taken, existing.ID) && (!oldest || existing.ID < oldest->ID))
                oldest = &existing;
        };

        for (uint32_t id : collider.Shapes)
            keepOldest(m_Shapes.at(id));
        for (const PlacedShape2D& gone : collider.GoneSinceStep)
            keepOldest(gone);

        PlacedShape2D shape;
        shape.ID = oldest ? oldest->ID : ++m_LastID;
        shape.Owner = collider.Owner;
        shape.Part = collider.Part;
        shape.Name = name;
        shape.Tag = *index;

        return shape;
    }

    void PlacedShapes2D::RemoveShapes(PlacedCollider& collider) {
        for (uint32_t id : collider.Shapes) {
            if (id <= m_LastSteppedID)
                collider.GoneSinceStep.push_back(m_Shapes.at(id));

            Remove(id);
        }

        collider.Shapes.clear();
    }

    void PlacedShapes2D::Add(const PlacedShape2D& shape) {
        m_Grid.Insert(shape.ID, shape.Bounds);
        m_Shapes[shape.ID] = shape;
    }

    void PlacedShapes2D::Remove(uint32_t id) {
        m_Grid.Remove(id, m_Shapes.at(id).Bounds);
        m_Shapes.erase(id);
    }
}
