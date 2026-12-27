#pragma once

#include <Animation/AnimSequence.h>
#include <Animation/Flipbook.h>
#include <Asset/AssetRef.h>
#include <Asset/Sprite.h>
#include <Graphics/Texture.h>

#include "Widget.h"

namespace Thane {
    class Picture : public Widget {
    public:
        Live<AssetRef<Thane::Sprite>> Sprite;

        Live<AssetRef<Thane::Flipbook>> Flipbook;
        float FramesPerSecond = AnimSequence::UsualFramesPerSecond;
        bool Loops = true;

        Live<Vec4f> Color = Vec4f(1.0f);
        float PixelSize = 1.0f;
        bool Stretches = false;

        Picture() = default;
        Picture(const Live<AssetRef<Thane::Sprite>>& sprite) : Sprite(sprite) {}
        Picture(const Live<AssetRef<Thane::Flipbook>>& flipbook) : Flipbook(flipbook) {}

        void Restart() { m_Ticks = 0.0f; }

        Fields( Sprite, Flipbook, FramesPerSecond, Loops, Color, PixelSize, Stretches );

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void OnUpdate(float seconds) override;
        void OnDraw(const AABB2D& box) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Picture>(); }

        Ref<Thane::Sprite> GetShownSprite() const;
        AABB2D FindPictureBox(const AABB2D& box) const;

    private:
        void MoveOn(float ticks);
        void MeasureFlipbook();
        uint32_t GetShownFrame() const;
        Ref<Texture2D> GetShownTexture() const;

        AABB2D FindWholePicture() const;
        float FindScale(const Vec2f& pixels, const Vec2f& room) const;
        bool FillsItsBox() const;

        Ref<Thane::Flipbook> m_Playing;
        float m_Ticks = 0.0f;

        AABB2D m_WholeFlipbook;
        uint32_t m_MeasuredVersion = 0;
    };
}
