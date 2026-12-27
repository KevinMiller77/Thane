#pragma once

#include <optional>

#include <Asset/AssetRef.h>
#include <Asset/FontAsset.h>
#include <Asset/Sprite.h>
#include <Audio/Sound.h>
#include <Math/Math.h>
#include <Motion/Ease.h>
#include <Utils/Fields.h>

namespace Thane {
    struct Paint {
        AssetRef<Thane::Sprite> Sprite;
        std::optional<Vec4f> Color;
        std::optional<float> PixelSize;

        bool IsColorWithoutSprite = false;

        void TakeMissingFrom(const Paint& weaker);

        Fields( Sprite, Color, PixelSize );
    };

    struct LookPart {
        Paint Back;
        Paint Fill;

        std::optional<Vec2f> Padding;
        std::optional<Vec2f> Size;

        AssetRef<FontAsset> Font;
        std::optional<float> TextSize;
        std::optional<Vec4f> TextColor;

        AssetRef<Thane::Sound> Sound;

        void TakeMissingFrom(const LookPart& weaker);
        void TakeMissingTextFrom(const LookPart& weaker);

        Fields( Back, Fill, Padding, Size, Font, TextSize, TextColor, Sound );
    };

    struct Look : LookPart {
        LookPart Focused;
        LookPart Pressed;
        LookPart Disabled;
        LookPart Chosen;

        std::optional<float> ChangeSeconds;
        std::optional<Thane::Ease> Ease;

        Fields( Back, Fill, Padding, Size, Font, TextSize, TextColor, Sound, Focused, Pressed, Disabled, Chosen, ChangeSeconds, Ease );
    };
}
