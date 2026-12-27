#pragma once

#include <optional>

#include "Live.h"
#include "Look.h"

namespace Thane {
    struct LivePaint {
        Live<AssetRef<Thane::Sprite>> Sprite;
        Live<std::optional<Vec4f>> Color;
        std::optional<float> PixelSize;

        Paint GetOver(const Paint& look) const {
            Paint paint;
            paint.Sprite = Sprite.Get();
            paint.Color = Color.Get();
            paint.PixelSize = PixelSize;
            paint.TakeMissingFrom(look);

            return paint;
        }

        template<typename Visit>
        void VisitValues(Visit&& visit) {
            visit(Sprite);
            visit(Color);
        }
    };
}
