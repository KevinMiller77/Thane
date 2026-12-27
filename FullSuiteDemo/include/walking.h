#pragma once

#include <Thane.h>

namespace Demo {
    Str( Move   );
    Str( Attack );
    Str( Use    );
    Str( PickUp );

    inline constexpr float WalkSpeed = 4.5f;

    struct ExitTarget {
        std::string Scene;
        std::string EntryPoint;
        Thane::Vec2f Outward;
    };

    class LeaveThroughExit : public Thane::NativeScript {
    protected:
        void OnUpdate(float ts) override;
    };

    class PlayerControl : public Thane::NativeScript, public Thane::TriggeredListener<Str::Attack>, public Thane::TriggeredListener<Str::Use>, public Thane::TriggeredListener<Str::PickUp> {
    protected:
        void OnUpdate(float ts) override;
        void OnEvent(const Thane::Triggered<Str::Attack>& action) override;
        void OnEvent(const Thane::Triggered<Str::Use>& action) override;
        void OnEvent(const Thane::Triggered<Str::PickUp>& action) override;
    };

    void RegisterWalking();
    void AddBody(Thane::Entity person);
    void RemoveBody(Thane::Entity person);
    void StartWalking(Thane::Entity hero);

    bool IsActing(Thane::Entity person);
    void Act(Thane::Entity person, const std::string& action);
}
