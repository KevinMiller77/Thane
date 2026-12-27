#pragma once

#include <Thane.h>

namespace Demo {
    struct Hits {
        int Left = 3;

        Fields( Left );
    };

    class TakeHits : public Thane::NativeScript {
    protected:
        void OnUpdate(float ts) override;
        void OnOverlapBegin(const Thane::Contact2D& contact) override;

    private:
        float m_FlashLeft = 0.0f;
    };

    void RegisterHitting();
}
