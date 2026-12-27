#include "UISettings.h"

#include <algorithm>
#include <cmath>

#include <Asset/AssetManager.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#include "UISounds.h"

namespace Thane {
    Str( DesignSize  );
    Str( Scale       );
    Str( TextScale   );
    Str( SoundVolume );

    LogStr( NotASize,   " must be above 0 in both directions" );
    LogStr( NotAScale,  " must be a number above 0" );
    LogStr( NotAVolume, " must be 0 or a number above it" );

    static constexpr float s_WholeStepTolerance = 0.0001f;

    struct StyleProblem {
        GUID ID;
        bool HasFile = false;
        uint32_t Saves = 0;

        bool operator==(const StyleProblem& other) const = default;
    };

    static UISettings s_Current;
    static Ref<UIStyle> s_LoadedStyle;
    static StyleProblem s_StyleProblem;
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

        if (!std::isfinite(SoundVolume) || SoundVolume < 0.0f)
            problems.push_back(std::string(Str::SoundVolume) + LogStr::NotAVolume);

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

        if (settings.Style.GetID() != s_Current.Style.GetID()) {
            s_LoadedStyle = nullptr;
            s_StyleProblem = {};
        }

        s_Current = settings;
        UISounds::MatchVolume();

        return true;
    }

    const UISettings& UISettings::GetCurrent() {
        return s_Current;
    }

    // Asked for again each time, because a game can make its style, or save another one, after the project was loaded
    Ref<UIStyle> UISettings::FindCurrentStyle() {
        const GUID& id = s_Current.Style.GetID();
        const Ref<UIStyle>& fromCode = s_Current.Style.Get();
        const StyleProblem found = { id, AssetManager::Exists<UIStyle>(id), AssetManager::CountSaves(id) };

        const bool isOnlyInCode = fromCode && !found.HasFile;
        if (isOnlyInCode || found == s_StyleProblem)
            return fromCode;

        const Ref<UIStyle> loaded = AssetManager::Load<UIStyle>(id);
        if (loaded->CouldNotBeLoaded()) {
            s_StyleProblem = found;
            return fromCode;
        }

        s_LoadedStyle = loaded;
        return loaded;
    }
}
