#include "PlacedShapes2D.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <utility>

#include <Asset/Asset.h>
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
    }

    static void ReportMissingMap(Entity entity) {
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
        const std::vector<entt::entity> changed = FindChanged();
        if (changed.empty())
            return;

        RemoveGoneColliders(changed);
        RefreshInOrder<ColliderComponent2D>(changed);
        RefreshInOrder<SpriteColliderComponent>(changed);
        RefreshInOrder<TileMapColliderComponent>(changed);

        m_DrawnShapes.clear();
    }

    // A game writes into its components without telling anybody. So what they look like is compared with the last time, and only who is found is looked at.
    // Some are found although they have no collider or are the same after all. The few maps are always among them
    std::vector<entt::entity> PlacedShapes2D::FindChanged() {
        std::vector<entt::entity> placedAnew;
        m_Snapshots.Transforms.TakeAndFindChanged(m_Scene.GetView<TransformComponent>(), placedAnew);
        m_Snapshots.Parents.TakeAndFindChanged(m_Scene.GetView<ParentComponent>(), placedAnew);
        m_Snapshots.Movers.TakeAndFindAddedOrRemoved(m_Scene.GetView<MoverComponent2D>(), placedAnew);

        std::vector<entt::entity> changed;
        for (entt::entity entity : placedAnew)
            AddWithChildren(entity, changed);

        m_Snapshots.Colliders.TakeAndFindChanged(m_Scene.GetView<ColliderComponent2D>(), changed);
        m_Snapshots.SpriteColliders.TakeAndFindChanged(m_Scene.GetView<SpriteColliderComponent>(), changed);
        m_Snapshots.TileMapColliders.TakeAndFindAddedOrRemoved(m_Scene.GetView<TileMapColliderComponent>(), changed);

        m_Snapshots.Sprites.TakeAndFindChanged(m_Scene.GetView<SpriteRendererComponent>(), changed);
        m_Snapshots.Animators.TakeAndFindChanged(m_Scene.GetView<SpriteAnimatorComponent>(), changed);
        FindChangedPictures(changed);

        for (entt::entity map : m_Scene.GetView<TileMapColliderComponent>())
            changed.push_back(map);

        return changed;
    }

    // An animator goes on without a change of its component, and so does an asset that gets another shape
    void PlacedShapes2D::FindChangedPictures(std::vector<entt::entity>& changed) {
        for (entt::entity animated : m_Scene.GetView<SpriteAnimatorComponent>()) {
            const auto collider = m_Colliders.find(animated);
            if (collider != m_Colliders.end() && collider->second.Source != GetSource({ animated, &m_Scene }))
                changed.push_back(animated);
        }

        const uint64_t assetChanges = Asset::GetChangeCountOfAll();
        if (std::exchange(m_Snapshots.AssetChanges, assetChanges) == assetChanges)
            return;

        for (const auto& [entity, collider] : m_Colliders) {
            if (GetAssetVersions(collider.Source) != collider.Source.AssetVersions)
                changed.push_back(entity);
        }
    }

    void PlacedShapes2D::AddWithChildren(entt::entity entity, std::vector<entt::entity>& found) const {
        found.push_back(entity);

        const Entity parent(entity, &m_Scene);
        if (!parent.HasComponent<ChildrenComponent>())
            return;

        for (const Entity& child : parent.GetComponent<ChildrenComponent>().Children)
            AddWithChildren(child, found);
    }

    // The oldest first, each once. So shapes get their IDs in the same order, whatever has changed about them
    template<typename T>
    void PlacedShapes2D::RefreshInOrder(const std::vector<entt::entity>& changed) {
        const auto colliders = m_Scene.GetView<T>();

        std::vector<ptrdiff_t> places;
        for (entt::entity entity : changed) {
            const auto found = colliders.find(entity);
            if (found != colliders.end())
                places.push_back(found - colliders.begin());
        }

        std::sort(places.begin(), places.end(), std::greater<>());
        places.erase(std::unique(places.begin(), places.end()), places.end());

        for (ptrdiff_t place : places)
            RefreshCollider({ colliders.begin()[place], &m_Scene });
    }

    // Who wasn't refreshed since the last step is where it was, with the same shapes
    void PlacedShapes2D::FinishStep() {
        const auto isMovedByEngine = [&](const Entity& owner) { return m_Scene.GetFieldAnimations()->IsMoving(owner) || m_Scene.GetEntityMoves().IsMoving(owner); };
        for (entt::entity entity : m_RefreshedSinceStep) {
            const auto found = m_Colliders.find(entity);
            if (found == m_Colliders.end())
                continue;

            if (!HasCollider({ entity, &m_Scene })) {
                m_Colliders.erase(found);
                continue;
            }

            PlacedCollider& collider = found->second;
            if (collider.HasTeleported() && !IsMoving(collider.Owner) && !isMovedByEngine(collider.Owner)) {
                collider.TeleportsInARow = collider.LastTeleport + 1 == m_StepNumber ? collider.TeleportsInARow + 1 : 1;
                collider.LastTeleport = m_StepNumber;

                if (collider.TeleportsInARow == s_SuspiciousTeleports)
                    LOG_WRN("[Physics] %s is moved by a script every step. Give it a mover, or it only teleports and stops for nothing\n", collider.Owner.GetName().c_str());
            }

            collider.SteppedPosition = collider.OwnerPosition;
            collider.GoneSinceStep.clear();
        }

        m_RefreshedSinceStep.clear();
        m_PassedInStep.clear();
        m_LastSteppedID = m_LastID;
        m_StepNumber++;
    }

    void PlacedShapes2D::Clear() {
        m_Colliders.clear();
        m_Shapes.clear();
        m_Grid = {};

        m_Snapshots = {};
        m_RefreshedSinceStep.clear();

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

    // Only one without a parent moves, and all that is below it belongs to it
    std::vector<uint32_t> PlacedShapes2D::GetMoving() const {
        std::vector<entt::entity> parts;
        for (entt::entity mover : m_Scene.GetView<MoverComponent2D>()) {
            if (IsMoving({ mover, &m_Scene }))
                AddWithChildren(mover, parts);
        }

        std::vector<uint32_t> moving;
        for (entt::entity part : parts) {
            const auto collider = m_Colliders.find(part);
            if (collider != m_Colliders.end())
                moving.insert(moving.end(), collider->second.Shapes.begin(), collider->second.Shapes.end());
        }
        std::sort(moving.begin(), moving.end());

        return moving;
    }

    std::unordered_set<uint32_t> PlacedShapes2D::GetArrived() const {
        std::unordered_set<uint32_t> arrived;
        for (entt::entity entity : m_RefreshedSinceStep) {
            const auto collider = m_Colliders.find(entity);
            if (collider == m_Colliders.end())
                continue;

            for (uint32_t id : collider->second.Shapes) {
                if (collider->second.HasTeleported() || id > m_LastSteppedID)
                    arrived.insert(id);
            }
        }

        return arrived;
    }

    // An entity that only lost its component stays until the next step, because the component can be back by then
    void PlacedShapes2D::RemoveGoneColliders(const std::vector<entt::entity>& changed) {
        for (entt::entity handle : changed) {
            const auto collider = m_Colliders.find(handle);
            if (collider == m_Colliders.end())
                continue;

            const Entity entity(handle, &m_Scene);
            if (!entity.IsValid()) {
                RemoveShapes(collider->second);
                m_Colliders.erase(collider);
            } else if (!HasCollider(entity)) {
                RefreshCollider(entity);
            }
        }
    }

    void PlacedShapes2D::RefreshCollider(Entity entity) {
        m_RefreshedSinceStep.insert(entity);

        PlacedCollider& collider = m_Colliders[entity];
        TransformComponent world = entity.GetWorldTransform();
        ShapeSource source = GetSource(entity);

        Entity owner = FindOwner(entity);
        if (collider.Owner != owner) {
            RemoveShapes(collider);
            collider.Owner = owner;
            collider.Part = entity;
            collider.Source = {};

            if (!source.Shown.Picture)
                ReportMissingPicture(entity);
            if (!source.Map)
                ReportMissingMap(entity);
        }

        Vec3f position = owner == entity ? world.Translation : owner.GetComponent<TransformComponent>().Translation;
        collider.OwnerPosition = { position.X, position.Y };

        const bool hasSameShapes = collider.Source == source;
        if (hasSameShapes && IsSamePlace(collider.World, world))
            return;

        collider.World = world;
        if (!hasSameShapes) {
            collider.Source = std::move(source);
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
    uint64_t PlacedShapes2D::GetAssetVersions(const ShapeSource& source) {
        uint64_t versions = source.Shown.Picture ? source.Shown.Picture->GetVersion() : 0;
        for (const FlippedPicture& picture : source.Passed)
            versions += picture.Picture->GetVersion();
        if (source.Map && source.Map->GetTileSet())
            versions += source.Map->GetTileSet()->GetVersion();

        return versions;
    }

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
        }

        if (entity.HasComponent<TileMapColliderComponent>() && entity.GetComponent<TileMapColliderComponent>().Enabled && entity.HasComponent<TileMapComponent>()) {
            source.Map = entity.GetComponent<TileMapComponent>().Map.Get();
            source.MapCollider = entity.GetComponent<TileMapColliderComponent>();
        }

        source.AssetVersions = GetAssetVersions(source);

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
                    shape = shapes.insert(shape, { drawn.Name, drawn.Tag, CreateRef<std::vector<ConvexShape2D>>() });

                for (const ConvexShape2D& piece : ConvexShape2D::Split(GetInWorldUnits(drawn, *picture, flipX, source.FlipY).Shape))
                    shape->Pieces->push_back(piece);

                if (isNew)
                    shape->EarliestPieces = shape->Pieces->size();
                if (i < source.Passed.size())
                    shape->PassedPieces = shape->Pieces->size();
            }
        }

        return shapes;
    }

    // Many things show the same picture, so its shapes are split only once while they are all refreshed
    Ref<std::vector<PlacedShapes2D::SplitShape>> PlacedShapes2D::GetDrawnShapes(const ShapeSource& source) {
        if (!source.Shown.Picture || !source.Passed.empty())
            return CreateRef<std::vector<SplitShape>>(JoinDrawnShapesByNameAndTag(source));

        Ref<std::vector<SplitShape>>& shapes = m_DrawnShapes[{ source.Shown.Picture, source.AssetVersions, source.Shown.FlipX, source.FlipY }];
        if (!shapes)
            shapes = CreateRef<std::vector<SplitShape>>(JoinDrawnShapesByNameAndTag(source));

        return shapes;
    }

    void PlacedShapes2D::ReadShapes(Entity entity, PlacedCollider& collider) {
        std::vector<PlacedShape2D> shapes;
        if (entity.HasComponent<ColliderComponent2D>()) {
            for (const Collider2D& own : entity.GetComponent<ColliderComponent2D>().GetColliders()) {
                if (own.Enabled)
                    AddShape(collider, { own.Name, own.Tag, CreateRef<std::vector<ConvexShape2D>>(ConvexShape2D::Split(own.Shape)) }, shapes);
            }
        }

        const ShapeSource& source = collider.Source;
        const Ref<std::vector<SplitShape>> drawnShapes = GetDrawnShapes(source);
        for (const SplitShape& drawn : *drawnShapes)
            AddShape(collider, drawn, shapes);

        if (source.Map && source.Map->GetTileSet())
            AddTiles(collider, shapes);

        if (source.Map && !source.MapCollider.EdgeTag.empty())
            AddMapEdge(collider, shapes);

        RemoveShapes(collider);
        std::erase_if(collider.GoneSinceStep, [&](const PlacedShape2D& gone) { return HasID(shapes, gone.ID); });

        for (PlacedShape2D& shape : shapes) {
            collider.Shapes.push_back(shape.ID);
            Add(std::move(shape));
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
        shapes.push_back(std::move(*shape));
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

        std::vector<ConvexShape2D> pieces;
        for (const CollisionShape2D& wall : walls) {
            for (const ConvexShape2D& piece : ConvexShape2D::Split(wall))
                pieces.push_back(piece);
        }

        shape->LocalPieces = CreateRef<const std::vector<ConvexShape2D>>(std::move(pieces));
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

    void PlacedShapes2D::Add(PlacedShape2D shape) {
        m_Grid.Insert(shape.ID, shape.Bounds);

        const uint32_t id = shape.ID;
        m_Shapes.insert_or_assign(id, std::move(shape));
    }

    void PlacedShapes2D::Remove(uint32_t id) {
        m_Grid.Remove(id, m_Shapes.at(id).Bounds);
        m_Shapes.erase(id);
    }
}
