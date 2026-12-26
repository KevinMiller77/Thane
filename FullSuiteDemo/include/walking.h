#pragma once

#include <Thane.h>

namespace Demo {
    Str( Move   );
    Str( Attack );
    Str( Use    );

    inline constexpr float WalkSpeed = 4.5f;

    struct ExitTarget {
        std::string Scene;
        std::string EntryPoint;
    };

    class LeaveThroughExit : public Thane::NativeScript {
    protected:
        void OnOverlapBegin(const Thane::Contact2D& contact) override;
    };

    class PlayerControl : public Thane::NativeScript, public Thane::TriggeredListener<Str::Attack>, public Thane::TriggeredListener<Str::Use> {
    protected:
        void OnUpdate(float ts) override;
        void OnEvent(const Thane::Triggered<Str::Attack>& action) override;
        void OnEvent(const Thane::Triggered<Str::Use>& action) override;
    };

    void RegisterWalking();
    void StartWalking(Thane::Entity hero);

    void Act(Thane::Entity person, const std::string& action);
}
