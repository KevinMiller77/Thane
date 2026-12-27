#pragma once

#include <string>
#include <vector>

#include <Math/Math.h>

namespace Thane {
    enum class UIFit { Height, Width, Both };

    struct UISettings {
        Vec2i DesignSize = { 1920, 1080 };
        UIFit Fit = UIFit::Height;
        bool WholeSteps = false;

        float Scale = 1.0f;
        float TextScale = 1.0f;

        float GetRealPixelsPerUIPixel(const Vec2f& windowInRealPixels) const;

        std::vector<std::string> FindProblems() const;

        static bool Use(const UISettings& settings);
        static const UISettings& GetCurrent();
    };
}
