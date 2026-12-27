#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Graphics/RecordedDrawing.h>
#include <Math/Math.h>

#include "ScreenMotion.h"

namespace Thane {
    class NativeScript;

    struct ClosingScreen {
        std::string Name;
        const NativeScript* Script = nullptr;
        int Layer = 0;
        uint64_t Order = 0;
        bool UsesAppTime = false;

        Ref<RecordedDrawing> Picture;
        ScreenMotion Drawn;
        ScreenMotion Closing;
        double Seconds = 0.0;

        void Draw(float realPixelsPerUIPixel) const;
    };

    class ClosingScreens {
    public:
        void Add(const ClosingScreen& screen) { m_Screens.push_back(screen); }
        void Forget(const std::string& name, const NativeScript* script);
        void Update(float seconds, float appSeconds, bool standsStill);

        void Draw(const Vec2f& sizeInUIPixels, float realPixelsPerUIPixel) const;

        const std::vector<ClosingScreen>& Get() const { return m_Screens; }

    private:
        std::vector<ClosingScreen> m_Screens;
    };
}
