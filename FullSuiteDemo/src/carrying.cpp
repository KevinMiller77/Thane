#include <carrying.h>

#include <cmath>
#include <numbers>

#include <opening.h>
#include <places.h>
#include <sounds.h>
#include <walking.h>

using namespace Thane;

namespace Demo {
    Str( PutDown );

    static constexpr float PickUpReach = 1.3f;
    static constexpr float PutDownDistance = 0.95f;
    static constexpr float PutDownRoom = 0.4f;

    static Entity GetLiftedBy(Entity holder) {
        if (!holder.HasComponent<ChildrenComponent>())
            return {};

        for (Entity child : holder.GetComponent<ChildrenComponent>().Children) {
            if (child.HasComponent<Liftable>())
                return child;
        }

        return {};
    }

    static float GetDistance(Entity a, Entity b) {
        return (GetPlace(a) - GetPlace(b)).Magnitude();
    }

    static bool IsOpenChest(Entity entity) {
        return entity.HasComponent<Openable>() && entity.GetComponent<Openable>().Kind == Str::Chest && entity.GetComponent<Openable>().IsOpen;
    }

    static Entity FindLiftable(Entity person) {
        Scene* scene = person.GetScene();
        Entity nearest;
        for (entt::entity handle : scene->GetView<Liftable>()) {
            Entity thing(handle, scene);
            const Entity holder = thing.GetParent();
            if (holder && !IsOpenChest(holder))
                continue;

            const float distance = GetDistance(person, holder ? holder : thing);
            if (distance <= PickUpReach && (!nearest || distance < GetDistance(person, nearest)))
                nearest = thing;
        }

        return nearest;
    }

    static Entity FindEmptyChest(Entity person) {
        Scene* scene = person.GetScene();
        for (entt::entity handle : scene->GetView<Openable>()) {
            if (Entity chest(handle, scene); IsOpenChest(chest) && !GetLiftedBy(chest) && GetDistance(person, chest) <= PickUpReach)
                return chest;
        }

        return {};
    }

    static bool HasRoom(Entity person, const Vec2f& place) {
        Scene* scene = person.GetScene();
        for (entt::entity handle : scene->GetView<Liftable>()) {
            if (Entity thing(handle, scene); !thing.GetParent() && (GetPlace(thing) - place).Magnitude() < PutDownRoom * 2.0f)
                return false;
        }

        const CollisionShape2D room = CollisionShape2D::Circle({ 0.0f, PutDownRoom * 0.5f }, PutDownRoom);
        return scene->GetPhysics().Overlap(room, place, { { CollisionTags::Solid, Str::Oil }, person }).empty();
    }

    // In front of the person, or else beside or behind them
    static std::optional<Vec2f> FindRoomToPutDown(Entity person) {
        const float facing = person.GetComponent<SpriteAnimatorComponent>().Animator->GetFacingAngle();
        for (float turn : { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f }) {
            const float angle = (facing + turn) * std::numbers::pi_v<float> / 180.0f;
            const Vec2f place = GetPlace(person) + Vec2f(std::cos(angle), std::sin(angle)) * PutDownDistance;
            if (HasRoom(person, place))
                return place;
        }

        return std::nullopt;
    }

    static void PickUp(Entity thing, Entity person) {
        if (thing.HasComponent<SpriteColliderComponent>())
            thing.GetComponent<SpriteColliderComponent>().Enabled = false;

        PutInto(thing, person, CarriedPlace);
    }

    static void PutDown(Entity thing, const Vec2f& place) {
        thing.ClearParent();
        Place(thing, place);
        thing.GetComponent<SpriteRendererComponent>().SortOffset = 0.0f;
        if (thing.HasComponent<SpriteColliderComponent>())
            thing.GetComponent<SpriteColliderComponent>().Enabled = true;

        PlayPutDown(thing);
    }

    void RegisterCarrying() {
        RegisterTypes<Liftable>();
    }

    static void PlayLiftable(Entity thing, const std::string& what) {
        if (thing.HasComponent<Liftable>() && !thing.GetComponent<Liftable>().Sound.empty())
            PlaySound(thing.GetComponent<Liftable>().Sound + what);
    }

    void PlayPickUp(Entity thing) {
        PlayLiftable(thing, Str::PickUp);
    }

    void PlayPutDown(Entity thing) {
        PlayLiftable(thing, Str::PutDown);
    }

    void PickUpOrPutDown(Entity person) {
        Entity carried = GetLiftedBy(person);
        if (!carried) {
            if (Entity thing = FindLiftable(person))
                PickUp(thing, person);
            return;
        }

        Entity chest = carried.GetComponent<Liftable>().FitsInChest ? FindEmptyChest(person) : Entity();
        if (chest)
            PutInto(carried, chest, InChestPlace);
        else if (std::optional<Vec2f> place = FindRoomToPutDown(person))
            PutDown(carried, *place);
    }
}
