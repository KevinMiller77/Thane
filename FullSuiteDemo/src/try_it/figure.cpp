#include <try_it/figure.h>

#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( MechanicAnimSet );

    Str( Idle   );
    Str( Walk   );
    Str( Run    );
    Str( Attack );
    Str( Use    );
    Str( Speed  );

    Str( Feet   );

    static constexpr float StillSpeed = 0.1f;

    AnimInstance& GetAnimator(Entity figure) {
        return *figure.GetComponent<SpriteAnimatorComponent>().Animator;
    }

    // Hurt goes to itself too, so a second one begins it again
    Ref<AnimStateMachine> MakeFigureMachine() {
        const Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(AssetManager::Load<AnimSet>(Str::MechanicAnimSet));
        machine->AddState(Str::Idle, Str::Idle);
        machine->AddState(Str::Walk, Str::Walk);
        machine->AddState(Str::Run, Str::Walk, 2.0f);
        machine->AddState(Str::Attack, Str::Attack);
        machine->AddState(Str::Hurt, Str::Use, 1.5f);

        machine->AddTransition("*", Str::Hurt).OnTrigger(Str::Hurt);
        machine->AddTransition(Str::Hurt, Str::Hurt).OnTrigger(Str::Hurt);
        for (const char* from : { Str::Idle, Str::Walk, Str::Run })
            machine->AddTransition(from, Str::Attack).OnTrigger(Str::Attack);

        machine->AddTransition(Str::Idle, Str::Walk).When(Str::Speed, Compare::Greater, StillSpeed);
        machine->AddTransition(Str::Walk, Str::Idle).When(Str::Speed, Compare::LessEqual, StillSpeed);
        machine->AddTransition(Str::Walk, Str::Run).WhenTrue(Str::Hurries);
        machine->AddTransition(Str::Run, Str::Walk).WhenFalse(Str::Hurries);
        machine->AddTransition(Str::Run, Str::Idle).When(Str::Speed, Compare::LessEqual, StillSpeed);
        machine->AddTransition(Str::Attack, Str::Idle).AfterSequenceEnds();
        machine->AddTransition(Str::Hurt, Str::Idle).AfterSequenceEnds();

        return machine;
    }

    void FigureControl::OnUpdate(float ts) {
        AnimInstance& animator = GetAnimator(GetEntity());
        const std::string& state = animator.GetStateName();
        const bool isActing = state == Str::Attack || state == Str::Hurt;
        const Vec2f direction = isActing ? Vec2f() : Actions::GetAxis2D(Str::TryMove);
        const float speed = animator.GetBool(Str::Hurries) ? Speed * 2.0f : Speed;

        GetComponent<MoverComponent2D>().Velocity = direction * speed;
        animator.SetFloat(Str::Speed, Vec2f::Magnitude(direction));
        animator.SetFacing(direction);
    }

    void FigureControl::Attack() {
        m_AttacksAsked++;
        GetAnimator(GetEntity()).SetTrigger(Str::Attack);
    }

    void FigureControl::GetHurt() {
        GetAnimator(GetEntity()).SetTrigger(Str::Hurt);
    }

    int CountNotifies::GetCount(const std::string& name) const {
        const auto found = m_Counts.find(name);
        return found != m_Counts.end() ? found->second : 0;
    }

    void CountNotifies::OnNotify(const std::string& name) {
        TryIt::Saw("Notify " + name + " " + std::to_string(++m_Counts[name]));
    }

    Entity AddPicturedFigure(Scene& scene, const std::string& name, const Vec3f& place, const Vec4f& color) {
        Entity figure = scene.CreateEntity(name);
        figure.GetComponent<TransformComponent>().Translation = place;
        figure.AddComponent<SpriteRendererComponent>(color);
        figure.AddComponent<SpriteAnimatorComponent>(AssetRef<AnimStateMachine>(MakeFigureMachine()));

        return figure;
    }

    // With a body, feet that hit walls, and the keys of the player
    Entity AddFigure(Scene& scene, const Vec3f& place) {
        Entity figure = AddPicturedFigure(scene, Str::Figure, place);
        figure.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.2f, 0.15f }, { 0.2f, 0.15f }, 0.15f), CollisionTags::Body, Str::Feet });
        figure.AddComponent<SpriteColliderComponent>();
        figure.AddComponent<MoverComponent2D>();
        figure.AddComponent<NativeScriptComponent>().Bind<FigureControl>().Bind<CountNotifies>();

        return figure;
    }

    Entity AddThingAt(Scene& scene, const std::string& name, const std::string& sprite, const Vec3f& place) {
        Entity thing = scene.CreateEntity(name);
        thing.GetComponent<TransformComponent>().Translation = place;
        thing.AddComponent<SpriteRendererComponent>().Sprite = AssetManager::Load<Sprite>(sprite + "Sprite");
        thing.AddComponent<SpriteColliderComponent>();

        return thing;
    }
}
