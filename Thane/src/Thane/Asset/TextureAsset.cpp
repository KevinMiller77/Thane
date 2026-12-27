#include "TextureAsset.h"

#include <Core/ThaneCommon.h>
#include <Storage/FieldsYAML.h>

namespace Thane {
    Str( Enlarged );

    Image TextureAsset::DecodePicture() const {
        Image picture = Image::Decode(GetFile());
        if (m_Enlarged == Enlarged::Smooth)
            picture.ColorTransparentPixels();

        return picture;
    }

    const Ref<Texture2D>& TextureAsset::GetTexture() {
        if (!m_Texture) {
            m_Texture = Texture2D::Create(DecodePicture());
            m_Texture->SetEnlarged(m_Enlarged);
        }

        return m_Texture;
    }

    void TextureAsset::SetEnlarged(Enlarged enlarged) {
        if (enlarged == m_Enlarged)
            return;

        m_Enlarged = enlarged;
        MarkDirty();

        if (!m_Texture)
            return;

        Image picture = DecodePicture();
        m_Texture->SetData(picture.Pixels.data(), (uint32_t)picture.Pixels.size());
        m_Texture->SetEnlarged(enlarged);
    }

    void TextureAsset::Serialize(YAML::Node& data) const {
        if (m_Enlarged != Enlarged::Sharp)
            data[Str::Enlarged] = SaveValue(m_Enlarged);
    }

    bool TextureAsset::Deserialize(const YAML::Node& data, uint32_t version) {
        if (data[Str::Enlarged])
            LoadValue(data[Str::Enlarged], m_Enlarged);

        return true;
    }

    bool TextureAsset::CanUse(const std::vector<uint8_t>& file) const {
        return Image::Decode(file).Loaded;
    }
}
