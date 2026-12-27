#include "ClosingScreens.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include <Graphics/Renderer2D.h>

namespace Thane {
    // From where it was drawn last, which is on its way in when it closes while it opens
    void ClosingScreen::Draw(float realPixelsPerUIPixel) const {
        const float part = Closing.Ease.Apply((float)(Seconds / Closing.Seconds));
        const Vec2f moved = (Closing.Offset - Drawn.Offset) * part;
        const Vec2f offset = { std::round(moved.X * realPixelsPerUIPixel) / realPixelsPerUIPixel, std::round(moved.Y * realPixelsPerUIPixel) / realPixelsPerUIPixel };
        const float opacity = std::clamp(Drawn.Opacity + (Closing.Opacity - Drawn.Opacity) * part, 0.0f, 1.0f);

        if (Picture && Drawn.Opacity > 0.0f)
            Renderer2D::DrawRecorded(*Picture, offset, opacity / Drawn.Opacity);
    }

    // When it is opened again, the new one takes its place. Those without a name of their own can't be told apart
    void ClosingScreens::Forget(const std::string& name, const NativeScript* script) {
        if (name.empty())
            return;

        std::erase_if(m_Screens, [&](const ClosingScreen& screen) { return screen.Name == name && screen.Script == script; });
    }

    // Of a list that is gone, so there are no open ones between them
    void ClosingScreens::Draw(const Vec2f& sizeInUIPixels, float realPixelsPerUIPixel) const {
        std::vector<ClosingScreen> fromBack = m_Screens;
        std::sort(fromBack.begin(), fromBack.end(), [](const ClosingScreen& below, const ClosingScreen& above) { return std::tie(below.Layer, below.Order) < std::tie(above.Layer, above.Order); });

        Renderer2D::DrawOnScreen(sizeInUIPixels, [&] {
            for (const ClosingScreen& screen : fromBack)
                screen.Draw(realPixelsPerUIPixel);
        });
    }

    void ClosingScreens::Update(float seconds, float appSeconds, bool standsStill) {
        for (ClosingScreen& screen : m_Screens) {
            if (screen.UsesAppTime)
                screen.Seconds += appSeconds;
            else if (!standsStill)
                screen.Seconds += seconds;
        }

        std::erase_if(m_Screens, [](const ClosingScreen& screen) { return screen.Seconds >= screen.Closing.Seconds; });
    }
}
