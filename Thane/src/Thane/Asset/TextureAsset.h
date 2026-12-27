#pragma once

#include <Asset/CopiedFileAsset.h>
#include <Core/Ref.h>
#include <Graphics/Image.h>
#include <Graphics/Texture.h>

namespace Thane {
    class TextureAsset : public CopiedFileAsset {
    public:
        static constexpr const char* TypeName = "Texture";
        const char* GetTypeName() const override { return TypeName; }

        const Ref<Texture2D>& GetTexture();

        void SetEnlarged(Enlarged enlarged);
        Enlarged GetEnlarged() const { return m_Enlarged; }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override;
        void OnFileChanged() override { m_Texture = nullptr; }

    private:
        Image DecodePicture() const;

        Enlarged m_Enlarged = Enlarged::Sharp;

        Ref<Texture2D> m_Texture;
    };
}
