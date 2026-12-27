#include <opening.h>

#include <places.h>
#include <sounds.h>

using namespace Thane;

namespace Demo {
    Str( Open   );
    Str( Closed );

    // A loaded thing is open at once, and doesn't play its opening again
    void OpenAndClose::OnCreate() {
        const bool isOpen = GetComponent<Openable>().IsOpen;
        AnimInstance& animator = *GetComponent<SpriteAnimatorComponent>().Animator;
        animator.SetBool(Str::Open, isOpen);
        animator.JumpToState(isOpen ? Str::Open : Str::Closed);
    }

    void OpenAndClose::OnUpdate(float ts) {
        AnimInstance& animator = *GetComponent<SpriteAnimatorComponent>().Animator;
        animator.SetBool(Str::Open, GetComponent<Openable>().IsOpen);

        if (!GetEntity().HasComponent<ChildrenComponent>())
            return;

        for (Entity inside : GetComponent<ChildrenComponent>().Children) {
            if (inside.HasComponent<SpriteRendererComponent>())
                inside.GetComponent<SpriteRendererComponent>().Hidden = animator.GetStateName() == Str::Closed;
        }
    }

    void OpenAndClose::Toggle() {
        bool& isOpen = GetComponent<Openable>().IsOpen;
        if (!isOpen || HasRoomToClose())
            isOpen = !isOpen;
    }

    // The colliders of a sprite are in pixels, a scene is in units
    bool OpenAndClose::HasRoomToClose() const {
        const Ref<Sprite> closed = AssetManager::Load<Sprite>(GetComponent<Openable>().Kind + Str::Closed + "Sprite");
        for (const Collider2D& collider : closed->GetColliders()) {
            CollisionShape2D shape = collider.Shape;
            for (Vec2f& point : shape.Points)
                point = closed->GetPixelFromPivot(point);

            if (!GetScene()->GetPhysics().Fits(GetEntity(), shape, collider.Tag))
                return false;
        }

        return true;
    }

    void RegisterOpening() {
        RegisterTypes<Openable, OpenAndClose>();
    }

    Entity AddOpenable(Scene& scene, const std::string& name, const std::string& kind, const Vec2f& place) {
        Entity thing = scene.CreateEntity(name);
        thing.AddComponent<SpriteRendererComponent>();
        thing.AddComponent<SpriteColliderComponent>();
        thing.AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(kind + "StateMachine"));
        thing.AddComponent<Openable>().Kind = kind;
        thing.AddComponent<NativeScriptComponent>().Bind<OpenAndClose>().Bind<SoundOnNotify>();
        Place(thing, place);

        return thing;
    }

    void SetOpen(Entity entity, bool isOpen) {
        entity.GetComponent<Openable>().IsOpen = isOpen;
    }
}
