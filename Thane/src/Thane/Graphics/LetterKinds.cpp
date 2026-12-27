#include "LetterKinds.h"

#include <algorithm>
#include <span>

namespace Thane {
    struct LetterRange {
        char32_t First;
        char32_t Last;
    };

    static bool IsInAny(char32_t letter, std::span<const LetterRange> ranges) {
        return std::any_of(ranges.begin(), ranges.end(), [&](const LetterRange& range) { return letter >= range.First && letter <= range.Last; });
    }

    // Control characters, and what only says how the letters around it are written.
    bool IsNeverDrawn(char32_t letter) {
        constexpr LetterRange Control            = { 0x0000, 0x001f };
        constexpr LetterRange MoreControl        = { 0x007f, 0x009f };
        constexpr LetterRange SoftHyphen         = { 0x00ad, 0x00ad };
        constexpr LetterRange GraphemeJoiner     = { 0x034f, 0x034f };
        constexpr LetterRange ArabicDirection    = { 0x061c, 0x061c };
        constexpr LetterRange MongolianVariants  = { 0x180b, 0x180f };
        constexpr LetterRange JoinersAndNoWidth  = { 0x200b, 0x200f };
        constexpr LetterRange LinesAndDirections = { 0x2028, 0x202e };
        constexpr LetterRange MoreDirections     = { 0x2060, 0x206f };
        constexpr LetterRange Variants           = { 0xfe00, 0xfe0f };
        constexpr LetterRange ByteOrderMark      = { 0xfeff, 0xfeff };
        constexpr LetterRange Tags               = { 0xe0000, 0xe007f };
        constexpr LetterRange MoreVariants       = { 0xe0100, 0xe01ef };

        constexpr LetterRange All[] = {
            Control, MoreControl, SoftHyphen, GraphemeJoiner, ArabicDirection, MongolianVariants, JoinersAndNoWidth,
            LinesAndDirections, MoreDirections, Variants, ByteOrderMark, Tags, MoreVariants
        };

        return IsInAny(letter, All);
    }

    // An accent or a similar mark that belongs to the letter before it.
    bool IsCombiningMark(char32_t letter) {
        constexpr LetterRange Accents         = { 0x0300, 0x036f };
        constexpr LetterRange Cyrillic        = { 0x0483, 0x0489 };
        constexpr LetterRange AccentsExtended = { 0x1ab0, 0x1aff };
        constexpr LetterRange AccentsMore     = { 0x1dc0, 0x1dff };
        constexpr LetterRange AroundSymbols   = { 0x20d0, 0x20ff };
        constexpr LetterRange ChineseTones    = { 0x302a, 0x302f };
        constexpr LetterRange JapaneseVoicing = { 0x3099, 0x309a };
        constexpr LetterRange Halves          = { 0xfe20, 0xfe2f };

        constexpr LetterRange All[] = { Accents, Cyrillic, AccentsExtended, AccentsMore, AroundSymbols, ChineseTones, JapaneseVoicing, Halves };

        return IsInAny(letter, All);
    }
}
