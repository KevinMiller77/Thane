#include <walking.h>

#include <carrying.h>
#include <opening.h>
#include <places.h>

using namespace Thane;

namespace Demo {
    Str( Speed );
    Str( Feet  );

    static constexpr float ReachRadius = 1.2f;
    static constexpr float MostlyOutward = 0.5f;

    static AnimInstance& GetAnimator(Entity person) {
        return *person.GetComponent<SpriteAnimatorComponent>().Animator;
    }

    bool IsActing(Entity person) {
        const std::string& state = GetAnimator(person).GetStateName();
        return state == Str::Attack || state == Str::Use;
    }

    void Act(Entity person, const std::string& action) {
        if (!IsActing(person))
            GetAnimator(person).SetTrigger(action);
    }

    // Only once they stand in the exit and still walk on outward, not when they brush past it
    void LeaveThroughExit::OnUpdate(float ts) {
        if (Scenes::IsSwitching())
            return;

        const ExitTarget& target = GetComponent<ExitTarget>();
        for (const Contact2D& contact : GetScene()->GetPhysics().GetTouching(GetEntity())) {
            if (!contact.Other.HasComponent<MoverComponent2D>())
                continue;

            Vec2f velocity = contact.Other.GetComponent<MoverComponent2D>().Velocity;
            const float depth = Vec2f::Dot(GetPlace(contact.Other) - GetPlace(GetEntity()), target.Outward);
            const float outward = Vec2f::Dot(velocity, target.Outward);
            if (depth > 0.0f && outward > velocity.Magnitude() * MostlyOutward) {
                Scenes::Switch(target.Scene, { .EntryPoint = target.EntryPoint });
                return;
            }
        }
    }

    void PlayerControl::OnUpdate(float ts) {
        const Vec2f direction = IsActing(GetEntity()) ? Vec2f(0.0f, 0.0f) : Actions::GetAxis2D(Str::Move);
        GetComponent<MoverComponent2D>().Velocity = direction * WalkSpeed;

        AnimInstance& animator = GetAnimator(GetEntity());
        animator.SetFloat(Str::Speed, Vec2f::Magnitude(direction));
        animator.SetFacing(direction);
    }

    void PlayerControl::OnEvent(const Triggered<Str::Attack>& action) {
        Act(GetEntity(), Str::Attack);
    }

    void PlayerControl::OnEvent(const Triggered<Str::Use>& action) {
        Act(GetEntity(), Str::Use);

        Entity found = GetScene()->GetPhysics().FindNearest<OpenAndClose>(CollisionShape2D::Circle({ 0.0f, 0.0f }, ReachRadius), GetPlace(GetEntity()), { CollisionTags::Solid });
        if (found)
            found.GetScript<OpenAndClose>()->Toggle();
    }

    void PlayerControl::OnEvent(const Triggered<Str::PickUp>& action) {
        if (!IsActing(GetEntity()))
            PickUpOrPutDown(GetEntity());
    }

    void RegisterWalking() {
        RegisterTypes<ExitTarget, LeaveThroughExit, PlayerControl>();
    }

    // Only someone with a mover can hit things that stand still
    void AddBody(Entity person) {
        person.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.2f, 0.15f }, { 0.2f, 0.15f }, 0.15f), CollisionTags::Body, Str::Feet });
        person.AddComponent<SpriteColliderComponent>();
        person.AddComponent<MoverComponent2D>();
    }

    void RemoveBody(Entity person) {
        person.RemoveComponent<MoverComponent2D>();
        person.RemoveComponent<SpriteColliderComponent>();
        person.RemoveComponent<ColliderComponent2D>();
    }

    void StartWalking(Entity hero) {
        if (hero.HasComponent<MoverComponent2D>())
            return;

        AddBody(hero);
        hero.GetComponent<NativeScriptComponent>().Bind<PlayerControl>();
    }
}
