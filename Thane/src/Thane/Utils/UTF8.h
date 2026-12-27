#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace Thane {
    namespace UTF8 {
        constexpr char32_t LastLetter = 0x10ffff;

        struct Letter {
            char32_t Value;
            size_t ByteCount;
        };

        std::optional<Letter> ReadLetter(const std::string& text, size_t start);
        std::string SpellOutBrokenBytes(const std::string& text);
    }
}
