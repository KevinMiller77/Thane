#include "Look.h"

namespace Thane {
    template<typename T>
    static void TakeIfMissing(std::optional<T>& mine, const std::optional<T>& weaker) {
        if (!mine)
            mine = weaker;
    }

    // An asset that couldn't be loaded counts as missing, so a look below it is seen instead
    template<typename T>
    static bool IsUsable(const AssetRef<T>& asset) {
        return asset.Get() && !asset.Get()->CouldNotBeLoaded();
    }

    template<typename T>
    static void TakeIfMissing(AssetRef<T>& mine, const AssetRef<T>& weaker) {
        if (!IsUsable(mine))
            mine = IsUsable(weaker) ? weaker : AssetRef<T>();
    }

    // A color tints the sprite of a weaker look. The other way round it was meant for a plain box, and would only make the sprite darker
    void Paint::TakeMissingFrom(const Paint& weaker) {
        const bool hasSprite = IsUsable(Sprite);
        if (Color) {
            IsColorWithoutSprite |= !hasSprite;
        } else {
            const bool isWithoutSprite = weaker.IsColorWithoutSprite || !IsUsable(weaker.Sprite);
            const bool isTaken = weaker.Color && !(hasSprite && isWithoutSprite);

            Color = isTaken ? weaker.Color : std::nullopt;
            IsColorWithoutSprite = isTaken && isWithoutSprite;
        }

        TakeIfMissing(Sprite, weaker.Sprite);
        TakeIfMissing(PixelSize, weaker.PixelSize);
    }

    void LookPart::TakeMissingFrom(const LookPart& weaker) {
        Back.TakeMissingFrom(weaker.Back);
        Fill.TakeMissingFrom(weaker.Fill);

        TakeIfMissing(Padding, weaker.Padding);
        TakeIfMissing(Size, weaker.Size);

        TakeMissingTextFrom(weaker);

        TakeIfMissing(Sound, weaker.Sound);
    }

    void LookPart::TakeMissingTextFrom(const LookPart& weaker) {
        TakeIfMissing(Font, weaker.Font);
        TakeIfMissing(TextSize, weaker.TextSize);
        TakeIfMissing(TextColor, weaker.TextColor);
    }
}
