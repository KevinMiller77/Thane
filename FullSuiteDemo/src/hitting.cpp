#include <hitting.h>

#include <algorithm>

#include <carrying.h>
#include <walking.h>

using namespace Thane;

namespace Demo {
    Str( Hits );

    static constexpr float FlashSeconds = 0.15f;

    static const Vec4f FlashColor = { 1.0f, 0.45f, 0.35f, 1.0f };
    static const Vec4f PlainColor = { 1.0f, 1.0f, 1.0f, 1.0f };

    void TakeHits::OnUpdate(float ts) {
        if (m_FlashLeft <= 0.0f)
            return;

        m_FlashLeft = std::max(m_FlashLeft - ts, 0.0f);
        GetComponent<SpriteRendererComponent>().Color = m_FlashLeft > 0.0f ? FlashColor : PlainColor;
    }

    void TakeHits::OnOverlapBegin(const Contact2D& contact) {
        if (contact.OtherTag != Str::Attack || GetComponent<Hits>().Left <= 0)
            return;

        PlayPutDown(GetEntity());
        m_FlashLeft = FlashSeconds;

        if (--GetComponent<Hits>().Left == 0)
            GetScene()->RemoveEntity(GetEntity());
    }

    void RegisterHitting() {
        RegisterType<Hits>(Str::Hits);
        RegisterTypes<TakeHits>();
    }
}
