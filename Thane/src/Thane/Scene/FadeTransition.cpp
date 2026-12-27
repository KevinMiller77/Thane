#include "FadeTransition.h"

#include <algorithm>

#include <Graphics/Renderer2D.h>

namespace Thane {
    void FadeTransition::Draw(float covered, const Vec2f& screenSize) {
        Vec3f center = { screenSize.X * 0.5f, screenSize.Y * 0.5f, 0.0f };
        Vec3f size = { screenSize.X, screenSize.Y, 1.0f };

        Renderer2D::DrawQuad(center, size, Vec3f(), GetColor(covered));
    }

    // The same for a covered part on both ways, so a switch that turns around in the middle doesn't jump.
    // An easing can go past its ends, but nothing covers more than all
    Vec4f FadeTransition::GetColor(float covered) const {
        return { Color.X, Color.Y, Color.Z, Color.W * std::clamp(Ease.Apply(covered), 0.0f, 1.0f) };
    }
}
