#pragma once

#include <sounds.h>

namespace Demo {
    Str( OpenMenu   );
    Str( CloseMenu  );
    Str( MoveInMenu );
    Str( Grab       );
    Str( OpenTryIt  );
    Str( OpenParts  );

    class PauseMenu : public Thane::AppState, public Thane::TriggeredListener<Str::CloseMenu>, public Thane::TriggeredListener<Str::MoveInMenu>, public Thane::TriggeredListener<Str::OpenTryIt>, public Thane::TriggeredListener<Str::OpenParts> {
    public:
        PauseMenu();

        void OnUpdate(float ts) override;
        void OnDraw(const Thane::Vec2f& screenSize) override;
        void OnDetach() override;

    protected:
        void OnEvent(const Thane::Triggered<Str::CloseMenu>& action) override;
        void OnEvent(const Thane::Triggered<Str::MoveInMenu>& action) override;
        void OnEvent(const Thane::Triggered<Str::OpenTryIt>& action) override;
        void OnEvent(const Thane::Triggered<Str::OpenParts>& action) override;

    private:
        void ChangeVolume(float change);
        void GrabSlider();

        size_t m_Chosen = 0;
        bool m_IsGrabbing = false;
    };
}
