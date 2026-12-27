#pragma once

#include <cstdint>
#include <optional>

#include <Asset/AssetRef.h>
#include <Asset/FontAsset.h>
#include <Graphics/Font.h>
#include <Graphics/TextLayout.h>
#include <Text/Text.h>

#include "Widget.h"

namespace Thane {
    class Label : public Widget {
    public:
        Live<Thane::Text> Text;

        AssetRef<FontAsset> Font;
        std::optional<float> Size;
        Live<std::optional<Vec4f>> Color;
        TextAlign Align = TextAlign::Left;

        bool RichText = false;
        float PromptSize = 1.0f;

        bool Wraps = true;
        uint32_t MaxLines = 0;
        TextOverflow Overflow = TextOverflow::Grow;
        float MinSize = 0.0f;

        Label(const Live<Thane::Text>& text = {}) : Text(text) {}

        Fields( Text, Font, Size, Color, Align, RichText, PromptSize, Wraps, MaxLines, Overflow, MinSize );

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;
        void OnDraw(const AABB2D& box) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Label>(); }

        TextLayout GetLayout() const { return FindLayout(m_Room); }

    private:
        TextLayout FindLayout(const Vec2f& room) const;
        float FindHeightLimit(float room) const;
        TextParams GetParams(const Vec2f& room) const;
        Ref<Thane::Font> FindFont() const;

        Vec2f m_Room;
    };
}
