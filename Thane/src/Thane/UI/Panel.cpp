#include "Panel.h"

namespace Thane {
    // With a background that is seen. Without one, the player clicks at what is behind it
    bool Panel::KeepsMouse() const {
        const Paint back = Back.GetOver(GetLook().Back);
        const bool isSeen = back.Color.value_or(Vec4f(1.0f)).W > 0.0f;

        return isSeen && (back.Sprite.Get() || back.Color);
    }
}
