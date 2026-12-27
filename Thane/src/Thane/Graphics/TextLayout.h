#pragma once

#include <Core/Ref.h>
#include <Events/InputCodes.h>
#include <Graphics/Font.h>
#include <Math/AABB2D.h>
#include <Math/Math.h>

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {

    enum class TextAlign { Left, Center, Right };

    enum class TextOverflow { Grow, Dots, Shrink };

    struct TextParams
    {
        TextAlign Align = TextAlign::Left;

        float Size = 1.0f;
        float MaxWidth = 0.0f;
        float MaxHeight = 0.0f;
        uint32_t MaxLines = 0;
        bool Wraps = true;

        TextOverflow Overflow = TextOverflow::Grow;
        float MinSize = 0.0f;

        Vec4f Color = { 1.0f, 1.0f, 1.0f, 1.0f };
        bool RichText = false;
        float PromptSize = 1.0f;

        bool operator==(const TextParams& other) const = default;
    };

    struct PlacedGlyph
    {
        const Thane::Glyph* Glyph;

        Vec2f Pen;

        Vec4f Color;
        bool Bold;
    };

    struct PlacedPrompt
    {
        InputCode Input;

        Vec2f Center;
        Vec2f Size;

        Vec4f Color;
    };

    struct TextLayout
    {
        std::vector<PlacedGlyph> Glyphs;
        std::vector<PlacedPrompt> Prompts;
        std::vector<Ref<const Font>> Fonts;

        AABB2D Bounds;
        float LetterSize = 1.0f;
    };

    TextLayout LayoutText(const std::string& text, const Font& font, const TextParams& params);

}
