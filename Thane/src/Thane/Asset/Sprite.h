#pragma once

#include <optional>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Asset/TextureAsset.h>
#include <Core/Ref.h>
#include <Math/Math.h>
#include <Math/Rect.h>
#include <Physics/Collider2D.h>

namespace Thane {
    enum class BorderMiddle { Stretch, Repeat };

    struct SpriteBorder {
        int Left = 0, Right = 0;
        int Bottom = 0, Top = 0;

        BorderMiddle Middle = BorderMiddle::Stretch;

        bool LeavesMiddle(const Vec2f& pictureSize) const;

        bool operator==(const SpriteBorder& other) const = default;
    };

    class Sprite : public Asset {
    public:
        static constexpr const char* TypeName = "Sprite";
        const char* GetTypeName() const override { return TypeName; }

        static constexpr float DefaultPixelsPerUnit = 32.0f;

        static Ref<Sprite> Create(const Ref<TextureAsset>& texture, const std::optional<Recti>& region = std::nullopt);

        void SetRegion(const std::optional<Recti>& region);
        const std::optional<Recti>& GetRegion() const { return m_Region; }

        void SetPivot(const Vec2f& pivot);
        Vec2f GetPivot() const;

        void SetPixelsPerUnit(float pixels);
        float GetPixelsPerUnit() const { return m_PixelsPerUnit; }

        void SetBorder(const SpriteBorder& border);
        const SpriteBorder& GetBorder() const;

        void AddCollider(const Collider2D& collider);
        void ClearColliders();
        const std::vector<Collider2D>& GetColliders() const { return m_Colliders; }
        Ref<Sprite> CopyWithColliders(const std::vector<Collider2D>& colliders) const;

        const Ref<Texture2D>& GetTexture() const;

        Vec2f GetSizeInPixels() const;
        Vec2f GetWorldSize() const;
        Vec2f GetCenterFromPivot(bool flipX = false, bool flipY = false) const;
        Vec2f GetPixelFromPivot(const Vec2f& pixel, bool flipX = false, bool flipY = false) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        AssetRef<TextureAsset> m_Texture;
        std::optional<Recti> m_Region;

        std::optional<Vec2f> m_Pivot;
        float m_PixelsPerUnit = DefaultPixelsPerUnit;

        SpriteBorder m_Border;

        std::vector<Collider2D> m_Colliders;

        mutable Ref<Texture2D> m_RegionTexture;
        mutable std::optional<SpriteBorder> m_FittingBorder;
    };
}
