#pragma once

#include <Graphics/TextLayout.h>

#include <string>

inline char FindEnglishLetter(const Thane::Glyph* glyph, const Thane::Font& font) {
    for (char letter = ' '; letter <= '~'; letter++) {
        if (glyph == font.GetOwnGlyph(letter))
            return letter;
    }

    return '?';
}

inline std::string GetPlacedWords(const Thane::TextLayout& layout, const Thane::Font& font) {
    std::string words;
    for (const Thane::PlacedGlyph& placed : layout.Glyphs)
        words += FindEnglishLetter(placed.Glyph, font);

    return words;
}
