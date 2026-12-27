#pragma once

#include <string>
#include <vector>

#include <Asset/AssetRef.h>
#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Math/Math.h>

#include "UIStyle.h"

namespace Thane {
    enum class UIFit { Height, Width, Both };

    struct UISettings {
        Vec2i DesignSize = { 1920, 1080 };
        UIFit Fit = UIFit::Height;
        bool WholeSteps = false;

        AssetRef<UIStyle> Style;
        float SoundVolume = 1.0f;

        float Scale = 1.0f;
        float TextScale = 1.0f;

        float GetRealPixelsPerUIPixel(const Vec2f& windowInRealPixels) const;

        std::vector<std::string> FindProblems() const;

        static bool Use(const UISettings& settings);
        static const UISettings& GetCurrent();

    THANE_INTERNAL:
        static Ref<UIStyle> FindCurrentStyle();
    };
}
