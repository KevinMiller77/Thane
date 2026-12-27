#include "FontAsset.h"

#include <utility>

namespace Thane {
    bool FontAsset::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        return CopiedFileAsset::DeserializeChunks(std::move(chunks), version) && CanUse(GetFile());
    }

    const Ref<Font>& FontAsset::GetFont() {
        if (!m_Font)
            m_Font = Font::Create(GetSharedFile());
        if (!m_Font)
            m_Font = Font::GetDefault();

        return m_Font;
    }

    void FontAsset::OnFileChanged() {
        m_Font = nullptr;
        Font::NoticeChangedFile(*this);
    }
}
