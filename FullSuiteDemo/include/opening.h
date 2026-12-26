#pragma once

#include <Thane.h>

namespace Demo {
    struct Openable {
        std::string Kind;
        bool IsOpen = false;

        Fields( Kind, IsOpen );
    };

    class OpenAndClose : public Thane::NativeScript {
    public:
        void Toggle();

    protected:
        void OnCreate() override;
        void OnUpdate(float ts) override;

    private:
        bool HasRoomToClose() const;
    };

    void RegisterOpening();

    Thane::Entity AddOpenable(Thane::Scene& scene, const std::string& name, const std::string& kind, const Thane::Vec2f& place);
    void SetOpen(Thane::Entity entity, bool isOpen);
}
