#include "UISettings.h"

#include <algorithm>
#include <cmath>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( DesignSize );
    Str( Scale      );
    Str( TextScale  );

    LogStr( NotASize,  " must be above 0 in both directions" );
    LogStr( NotAScale, " must be a number above 0" );

    static constexpr float s_WholeStepTolerance = 0.0001f;

    static UISettings s_Current;
    static bool s_HasLoggedSmallWindow = false;

    static float FitDesignSize(const UISettings& settings, const Vec2f& window) {
        float height = window.Y / (float)settings.DesignSize.Y;
        float width = window.X / (float)settings.DesignSize.X;

        switch (settings.Fit) {
            case UIFit::Width: return width;
            case UIFit::Both:  return std::min(width, height);
            default:           return height;
        }
    }

    static void LogSmallWindowOnce(const Vec2f& window) {
        if (s_HasLoggedSmallWindow)
            return;

        s_HasLoggedSmallWindow = true;
        LOG_INF("[UI] The window has %.0f x %.0f real pixels, less than DesignSize, so the UI is made smaller without WholeSteps\n", window.X, window.Y);
    }

    float UISettings::GetRealPixelsPerUIPixel(const Vec2f& windowInRealPixels) const {
        const float fit = FitDesignSize(*this, windowInRealPixels);
        if (fit <= 0.0f)
            return Scale;

        const float pixels = fit * Scale;
        if (!WholeSteps)
            return pixels;

        const float wholePixels = std::floor(pixels + s_WholeStepTolerance);
        if (fit < 1.0f && wholePixels < 1.0f) {
            LogSmallWindowOnce(windowInRealPixels);
            return pixels;
        }

        return std::max(wholePixels, 1.0f);
    }

    std::vector<std::string> UISettings::FindProblems() const {
        std::vector<std::string> problems;
        if (DesignSize.X <= 0 || DesignSize.Y <= 0)
            problems.push_back(std::string(Str::DesignSize) + LogStr::NotASize);

        if (!std::isfinite(Scale) || Scale <= 0.0f)
            problems.push_back(std::string(Str::Scale) + LogStr::NotAScale);

        if (!std::isfinite(TextScale) || TextScale <= 0.0f)
            problems.push_back(std::string(Str::TextScale) + LogStr::NotAScale);

        return problems;
    }

    bool UISettings::Use(const UISettings& settings) {
        std::vector<std::string> problems = settings.FindProblems();
        for (const std::string& problem : problems)
            LOG_ERR("[UI] These settings aren't used. %s\n", problem.c_str());

        if (!problems.empty())
            return false;

        if (settings.DesignSize != s_Current.DesignSize || settings.Fit != s_Current.Fit || settings.WholeSteps != s_Current.WholeSteps)
            s_HasLoggedSmallWindow = false;

        s_Current = settings;

        return true;
    }

    const UISettings& UISettings::GetCurrent() {
        return s_Current;
    }
}
