#include "Sprite.h"

#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Storage/FieldsYAML.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Texture       );
    Str( Region        );
    Str( Pivot         );
    Str( PixelsPerUnit );
    Str( Border        );
    Str( Colliders     );

    static bool HasNegativeSide(const SpriteBorder& border) {
        return border.Left < 0 || border.Right < 0 || border.Bottom < 0 || border.Top < 0;
    }

    bool SpriteBorder::LeavesMiddle(const Vec2f& pictureSize) const {
        return Left < pictureSize.X - Right && Bottom < pictureSize.Y - Top;
    }

    Ref<Sprite> Sprite::Create(const Ref<TextureAsset>& texture, const std::optional<Recti>& region) {
        Ref<Sprite> sprite = CreateRef<Sprite>();
        sprite->m_Texture = texture;
        sprite->m_Region = region;

        return sprite;
    }

    void Sprite::SetRegion(const std::optional<Recti>& region) {
        m_Region = region;
        m_RegionTexture = nullptr;
        m_FittingBorder.reset();
        MarkDirty();
    }

    void Sprite::SetPivot(const Vec2f& pivot) {
        m_Pivot = pivot;
        MarkDirty();
    }

    Vec2f Sprite::GetPivot() const {
        return m_Pivot ? *m_Pivot : GetSizeInPixels() * 0.5f;
    }

    void Sprite::SetPixelsPerUnit(float pixels) {
        if (!std::isfinite(pixels) || pixels <= 0.0f) {
            LOG_ERR("[Sprite] %s can't have %.3f pixels per unit. It has to be above 0, so it keeps %.3f\n", GetCodeNameOrID().c_str(), pixels, m_PixelsPerUnit);
            return;
        }

        m_PixelsPerUnit = pixels;
        MarkDirty();
    }

    void Sprite::SetBorder(const SpriteBorder& border) {
        if (HasNegativeSide(border)) {
            LOG_ERR("[Sprite] %s can't have a border below zero, so it keeps the one it has\n", GetCodeNameOrID().c_str());
            return;
        }

        m_Border = border;
        m_FittingBorder.reset();
        MarkDirty();
    }

    // None if the border is as wide as the picture. A missing picture has no size to compare with.
    const SpriteBorder& Sprite::GetBorder() const {
        if (m_FittingBorder)
            return *m_FittingBorder;

        if (m_Border == SpriteBorder() || (!m_Region && !GetTexture()->IsValid()))
            return m_Border;

        m_FittingBorder = m_Border;
        if (!m_Border.LeavesMiddle(GetSizeInPixels())) {
            LOG_ERR("[Sprite] The border of %s leaves nothing of its picture in the middle, so it isn't used\n", GetCodeNameOrID().c_str());
            m_FittingBorder = SpriteBorder();
        }

        return *m_FittingBorder;
    }

    void Sprite::AddCollider(const Collider2D& collider) {
        Collider2D::AddTo(m_Colliders, collider, GetCodeNameOrID());
        MarkDirty();
    }

    void Sprite::ClearColliders() {
        m_Colliders.clear();
        MarkDirty();
    }

    Ref<Sprite> Sprite::CopyWithColliders(const std::vector<Collider2D>& colliders) const {
        Ref<Sprite> copy = CreateRef<Sprite>();
        copy->SetCodeName(GetCodeName());

        copy->m_Texture = m_Texture;
        copy->m_Region = m_Region;
        copy->m_Pivot = m_Pivot;
        copy->m_PixelsPerUnit = m_PixelsPerUnit;
        copy->m_Border = m_Border;
        copy->m_Colliders = colliders;

        return copy;
    }

    const Ref<Texture2D>& Sprite::GetTexture() const {
        if (m_RegionTexture)
            return m_RegionTexture;

        Ref<TextureAsset> asset = m_Texture.Get() ? m_Texture.Get() : CreateRef<TextureAsset>();
        m_RegionTexture = asset->GetTexture();

        if (m_Region && m_Region->IsInside((int)m_RegionTexture->GetWidth(), (int)m_RegionTexture->GetHeight()))
            m_RegionTexture = m_RegionTexture->GetSubTexture(m_Region->Left, m_Region->Bottom, m_Region->Width, m_Region->Height);
        else if (m_Region)
            LOG_ERR("[Sprite] %s shows a region outside its texture\n", GetCodeNameOrID().c_str());

        return m_RegionTexture;
    }

    Vec2f Sprite::GetSizeInPixels() const {
        if (m_Region)
            return { (float)m_Region->Width, (float)m_Region->Height };

        return { (float)GetTexture()->GetWidth(), (float)GetTexture()->GetHeight() };
    }

    Vec2f Sprite::GetWorldSize() const {
        return GetSizeInPixels() * (1.0f / m_PixelsPerUnit);
    }

    Vec2f Sprite::GetCenterFromPivot(bool flipX, bool flipY) const {
        return GetPixelFromPivot(GetSizeInPixels() * 0.5f, flipX, flipY);
    }

    Vec2f Sprite::GetPixelFromPivot(const Vec2f& pixel, bool flipX, bool flipY) const {
        Vec2f offset = (pixel - GetPivot()) * (1.0f / m_PixelsPerUnit);

        return { flipX ? -offset.X : offset.X, flipY ? -offset.Y : offset.Y };
    }

    void Sprite::Serialize(YAML::Node& data) const {
        data[Str::Texture] = m_Texture;
        if (m_Region)
            data[Str::Region] = *m_Region;
        if (m_Pivot)
            data[Str::Pivot] = *m_Pivot;
        data[Str::PixelsPerUnit] = m_PixelsPerUnit;
        if (m_Border != SpriteBorder())
            data[Str::Border] = SaveValue(m_Border);

        if (!m_Colliders.empty())
            data[Str::Colliders] = m_Colliders;
    }

    bool Sprite::Deserialize(const YAML::Node& data, uint32_t version) {
        m_PixelsPerUnit = data[Str::PixelsPerUnit].as<float>();
        if (!(m_PixelsPerUnit > 0.0f))
            return false;

        if (data[Str::Region]) {
            m_Region = data[Str::Region].as<Recti>();
            if (m_Region->Width <= 0 || m_Region->Height <= 0)
                return false;
        }

        if (data[Str::Pivot])
            m_Pivot = data[Str::Pivot].as<Vec2f>();

        if (data[Str::Border]) {
            LoadValue(data[Str::Border], m_Border);
            if (HasNegativeSide(m_Border))
                return false;
        }

        if (data[Str::Colliders])
            m_Colliders = data[Str::Colliders].as<std::vector<Collider2D>>();

        m_Texture = data[Str::Texture].as<AssetRef<TextureAsset>>();

        return true;
    }
}
