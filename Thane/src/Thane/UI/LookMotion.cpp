#include "LookMotion.h"

#include <algorithm>

namespace Thane {
    // An ease can go past its end, but a color can't be less than nothing
    static Vec4f GetColorBetween(const Vec4f& from, const Vec4f& to, float part) {
        Vec4f color = from + (to - from) * part;
        for (int i = 0; i < 4; i++)
            color[i] = std::max(color[i], 0.0f);
        color.W = std::min(color.W, 1.0f);

        return color;
    }

    static Vec4f MakeClear(const Vec4f& color) {
        return { color.X, color.Y, color.Z, 0.0f };
    }

    // Another sprite is there at once. A sprite without a color is white, and a box without one isn't there, so it fades in
    static Paint GetPaintBetween(const Paint& from, const Paint& to, float part) {
        const bool hasSprite = to.Sprite.Get() != nullptr;
        const bool hasSameSprite = from.Sprite.Get() == to.Sprite.Get();
        if (!hasSameSprite || (!from.Color && !to.Color))
            return to;

        const Vec4f fromColor = from.Color.value_or(hasSprite ? Vec4f(1.0f) : MakeClear(to.Color.value_or(Vec4f())));
        const Vec4f toColor = to.Color.value_or(hasSprite ? Vec4f(1.0f) : MakeClear(fromColor));

        Paint shown = to;
        shown.Color = GetColorBetween(fromColor, toColor, part);
        shown.IsColorWithoutSprite = to.Color ? to.IsColorWithoutSprite : from.IsColorWithoutSprite;

        return shown;
    }

    static Vec2f GetSizeBetween(const Vec2f& from, const Vec2f& to, float part) {
        const Vec2f size = from + (to - from) * part;
        return { std::max(size.X, 0.0f), std::max(size.Y, 0.0f) };
    }

    // A font and a sound have nothing in between, and what only one of both says has no value to come from
    LookPart LookMotion::GetShown(double now) const {
        if (IsOver(now))
            return m_Goal;

        const float part = m_Ease.Apply((float)((now - m_StartedAt) / m_Seconds));

        LookPart shown = m_Goal;
        shown.Back = GetPaintBetween(m_From.Back, m_Goal.Back, part);
        shown.Fill = GetPaintBetween(m_From.Fill, m_Goal.Fill, part);
        if (m_From.Padding || m_Goal.Padding)
            shown.Padding = GetSizeBetween(m_From.Padding.value_or(Vec2f()), m_Goal.Padding.value_or(Vec2f()), part);
        if (m_From.Size && m_Goal.Size)
            shown.Size = GetSizeBetween(*m_From.Size, *m_Goal.Size, part);
        if (m_From.TextSize && m_Goal.TextSize)
            shown.TextSize = std::max(*m_From.TextSize + (*m_Goal.TextSize - *m_From.TextSize) * part, 0.0f);
        if (m_From.TextColor && m_Goal.TextColor)
            shown.TextColor = GetColorBetween(*m_From.TextColor, *m_Goal.TextColor, part);

        return shown;
    }
}
