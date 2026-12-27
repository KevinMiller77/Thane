#include "FontAsset.h"

namespace Thane {
    const Ref<Font>& FontAsset::GetFont() {
        if (!m_Font)
            m_Font = Font::Create(GetSharedFile());
        if (!m_Font)
            m_Font = Font::GetDefault();

        return m_Font;
    }
}
