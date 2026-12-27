#include "UTF8.h"

#include <cstdint>
#include <cstdio>

namespace Thane {
    // The letter that starts at this byte, or nothing if no letter starts there.
    std::optional<UTF8::Letter> UTF8::ReadLetter(const std::string& text, size_t start) {
        uint8_t first = (uint8_t)text[start];
        if (first < 0x80)
            return Letter { first, 1 };

        bool isStart = first >= 0xc0 && first < 0xf8;
        size_t byteCount = first >= 0xf0 ? 4 : first >= 0xe0 ? 3 : 2;
        if (!isStart || byteCount > text.size() - start)
            return std::nullopt;

        char32_t value = first & (0x7f >> byteCount);
        for (size_t i = 1; i < byteCount; i++) {
            uint8_t next = (uint8_t)text[start + i];
            if ((next & 0xc0) != 0x80)
                return std::nullopt;

            value = (value << 6) | (next & 0x3f);
        }

        constexpr char32_t FirstWithByteCount[] = { 0, 0, 0x80, 0x800, 0x10000 };
        bool isHalfOfUTF16Pair = value >= 0xd800 && value <= 0xdfff;
        if (value < FirstWithByteCount[byteCount] || isHalfOfUTF16Pair || value > LastLetter)
            return std::nullopt;

        return Letter { value, byteCount };
    }

    std::string UTF8::SpellOutBrokenBytes(const std::string& text) {
        std::string spelled;

        for (size_t i = 0; i < text.size();) {
            if (std::optional<Letter> letter = ReadLetter(text, i)) {
                spelled += text.substr(i, letter->ByteCount);
                i += letter->ByteCount;
                continue;
            }

            char code[5];
            std::snprintf(code, sizeof(code), "\\x%02x", (uint8_t)text[i]);
            spelled += code;
            i++;
        }

        return spelled;
    }
}
