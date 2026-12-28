#pragma once

#include <map>
#include <string>

#include <Thane.h>

namespace Demo {
    Str( TryMove   );
    Str( TryAttack );
    Str( TryHurt   );

    Str( Figure  );
    Str( Hurries );
    Str( Hurt    );

    class FigureControl : public Thane::NativeScript, public Thane::TriggeredListener<Str::TryAttack>, public Thane::TriggeredListener<Str::TryHurt> {
    public:
        float Speed = 4.5f;

        void Attack();
        void GetHurt();

        int GetAttacksAsked() const { return m_AttacksAsked; }

    protected:
        void OnUpdate(float ts) override;
        void OnEvent(const Thane::Triggered<Str::TryAttack>& action) override { Attack(); }
        void OnEvent(const Thane::Triggered<Str::TryHurt>& action) override { GetHurt(); }

    private:
        int m_AttacksAsked = 0;
    };

    class CountNotifies : public Thane::NativeScript {
    public:
        int GetCount(const std::string& name) const;

    protected:
        void OnNotify(const std::string& name) override;

    private:
        std::map<std::string, int> m_Counts;
    };

    Thane::AnimInstance& GetAnimator(Thane::Entity figure);
    Ref<Thane::AnimStateMachine> MakeFigureMachine();

    Thane::Entity AddPicturedFigure(Thane::Scene& scene, const std::string& name, const Thane::Vec3f& place, const Thane::Vec4f& color = { 1.0f, 1.0f, 1.0f, 1.0f });
    Thane::Entity AddFigure(Thane::Scene& scene, const Thane::Vec3f& place);
    Thane::Entity AddThingAt(Thane::Scene& scene, const std::string& name, const std::string& sprite, const Thane::Vec3f& place);
}
