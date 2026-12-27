#include "Label.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <Graphics/Renderer2D.h>

#include "UISettings.h"

namespace Thane {
    static constexpr float s_NoRoom = 0.0001f;

    Vec2f Label::GetContentSize(const Vec2f& room) const {
        const Vec2f children = Widget::GetContentSize(room);
        const Vec2f text = FindLayout(room).Bounds.GetSize();

        return { std::max(children.X, text.X), std::max(children.Y, text.Y) };
    }

    void Label::PlaceChildren(const AABB2D& box) {
        m_Room = box.GetSize();
        Widget::PlaceChildren(box);
    }

    // Laid out in the exact room and only moved to whole pixels, or the words could break elsewhere than when they were measured
    void Label::OnDraw(const AABB2D& box) {
        const TextLayout layout = GetLayout();
        Renderer2D::DrawString(layout, { box.Min.X, box.Max.Y - layout.Bounds.Max.Y, 0.0f });
    }

    Ref<Thane::Font> Label::FindFont() const {
        for (const AssetRef<FontAsset>& font : { Font, GetLook().Font }) {
            if (font.Get() && !font.Get()->CouldNotBeLoaded())
                return font.Get()->GetFont();
        }

        return Thane::Font::GetDefault();
    }

    // No room at all is still a limit, while 0 means that there is none. What its parent has left is no limit
    float Label::FindHeightLimit(float room) const {
        if (HasRoomToFill(Y))
            return std::max(room, s_NoRoom);

        return std::isfinite(MaxHeight) ? std::max(MaxHeight - GetPadding().Y * 2.0f, s_NoRoom) : 0.0f;
    }

    TextParams Label::GetParams(const Vec2f& room) const {
        const float scale = UISettings::GetCurrent().TextScale;

        TextParams params;
        params.Align = Align;
        params.Size = Size.value_or(GetLook().TextSize.value_or(params.Size)) * scale;
        params.MaxWidth = std::max(room.X, s_NoRoom);
        params.MaxHeight = FindHeightLimit(room.Y);
        params.MaxLines = MaxLines;
        params.Wraps = Wraps;
        params.Overflow = Overflow;
        params.MinSize = MinSize * scale;
        params.Color = Color.Get().value_or(GetLook().TextColor.value_or(params.Color));
        params.RichText = RichText;
        params.PromptSize = PromptSize;

        return params;
    }

    TextLayout Label::FindLayout(const Vec2f& room) const {
        const std::string words = RichText ? Text.Get().GetRichText() : Text.Get().Get();
        const Ref<Thane::Font> font = FindFont();

        return font ? LayoutText(words, *font, GetParams(room)) : TextLayout();
    }
}
