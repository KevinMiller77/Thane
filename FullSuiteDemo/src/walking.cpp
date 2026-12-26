#include <walking.h>

#include <opening.h>
#include <places.h>

using namespace Thane;

namespace Demo {
    Str( Speed );
    Str( Feet  );

    static constexpr float ReachRadius = 1.2f;

    static AnimInstance& GetAnimator(Entity person) {
        return *person.GetComponent<SpriteAnimatorComponent>().Animator;
    }

    static bool IsActing(Entity person) {
        const std::string& state = GetAnimator(person).GetStateName();
        return state == Str::Attack || state == Str::Use;
    }

    void Act(Entity person, const std::string& action) {
        if (!IsActing(person))
            GetAnimator(person).SetTrigger(action);
    }

    void LeaveThroughExit::OnOverlapBegin(const Contact2D& contact) {
        if (contact.AlreadyInside || !contact.Other.HasComponent<MoverComponent2D>() || Scenes::IsSwitching())
            return;

        const ExitTarget& target = GetComponent<ExitTarget>();
        Scenes::Switch(target.Scene, { .EntryPoint = target.EntryPoint });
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

    void RegisterWalking() {
        RegisterTypes<ExitTarget, LeaveThroughExit, PlayerControl>();
    }

    void StartWalking(Entity hero) {
        if (hero.HasComponent<MoverComponent2D>())
            return;

        hero.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.2f, 0.15f }, { 0.2f, 0.15f }, 0.15f), CollisionTags::Body, Str::Feet });
        hero.AddComponent<MoverComponent2D>();
        hero.AddComponent<NativeScriptComponent>().Bind<PlayerControl>();
    }
}
