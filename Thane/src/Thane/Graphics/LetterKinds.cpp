#include "LetterKinds.h"

#include <algorithm>
#include <span>
#include <string_view>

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
        constexpr LetterRange HebrewVowels    = { 0x0591, 0x05bd };
        constexpr LetterRange HebrewRafe      = { 0x05bf, 0x05bf };
        constexpr LetterRange HebrewShinDots  = { 0x05c1, 0x05c2 };
        constexpr LetterRange HebrewDots      = { 0x05c4, 0x05c5 };
        constexpr LetterRange HebrewQamats    = { 0x05c7, 0x05c7 };
        constexpr LetterRange ArabicSigns     = { 0x0610, 0x061a };
        constexpr LetterRange ArabicVowels    = { 0x064b, 0x065f };
        constexpr LetterRange ArabicAlef      = { 0x0670, 0x0670 };
        constexpr LetterRange KoranSigns      = { 0x06d6, 0x06dc };
        constexpr LetterRange KoranMarks      = { 0x06df, 0x06e4 };
        constexpr LetterRange KoranHigh       = { 0x06e7, 0x06e8 };
        constexpr LetterRange KoranLow        = { 0x06ea, 0x06ed };
        constexpr LetterRange ThaiShortA      = { 0x0e31, 0x0e31 };
        constexpr LetterRange ThaiVowels      = { 0x0e34, 0x0e3a };
        constexpr LetterRange ThaiTones       = { 0x0e47, 0x0e4e };
        constexpr LetterRange AccentsExtended = { 0x1ab0, 0x1aff };
        constexpr LetterRange AccentsMore     = { 0x1dc0, 0x1dff };
        constexpr LetterRange AroundSymbols   = { 0x20d0, 0x20ff };
        constexpr LetterRange ChineseTones    = { 0x302a, 0x302f };
        constexpr LetterRange JapaneseVoicing = { 0x3099, 0x309a };
        constexpr LetterRange Halves          = { 0xfe20, 0xfe2f };

        constexpr LetterRange All[] = {
            Accents, Cyrillic, HebrewVowels, HebrewRafe, HebrewShinDots, HebrewDots, HebrewQamats,
            ArabicSigns, ArabicVowels, ArabicAlef, KoranSigns, KoranMarks, KoranHigh, KoranLow, ThaiShortA, ThaiVowels, ThaiTones,
            AccentsExtended, AccentsMore, AroundSymbols, ChineseTones, JapaneseVoicing, Halves
        };

        return IsInAny(letter, All);
    }

    // Also the wide one of Chinese and Japanese, but not those that hold two words together.
    bool IsSpace(char32_t letter) {
        constexpr char32_t WideSpace = 0x3000;
        return letter == ' ' || letter == WideSpace;
    }

    bool IsChineseJapaneseOrKorean(char32_t letter) {
        constexpr LetterRange KoreanParts           = { 0x1100, 0x11ff };
        constexpr LetterRange ChineseRadicals       = { 0x2e80, 0x2fdf };
        constexpr LetterRange MarksAndJapanese      = { 0x2ff0, 0x33ff };
        constexpr LetterRange RareChinese           = { 0x3400, 0x4dbf };
        constexpr LetterRange Chinese               = { 0x4e00, 0x9fff };
        constexpr LetterRange OldKoreanParts        = { 0xa960, 0xa97f };
        constexpr LetterRange Korean                = { 0xac00, 0xd7ff };
        constexpr LetterRange ChineseForOldEncoding = { 0xf900, 0xfaff };
        constexpr LetterRange UprightAndSmallMarks  = { 0xfe30, 0xfe6f };
        constexpr LetterRange HalfAndFullWidth      = { 0xff00, 0xffef };
        constexpr LetterRange RarestChinese         = { 0x20000, 0x3ffff };

        constexpr LetterRange All[] = {
            KoreanParts, ChineseRadicals, MarksAndJapanese, RareChinese, Chinese, OldKoreanParts, Korean,
            ChineseForOldEncoding, UprightAndSmallMarks, HalfAndFullWidth, RarestChinese
        };

        return IsInAny(letter, All);
    }

    // Where there is no space. Beside a Chinese, Japanese or Korean letter a line can end, but marks stay with the letter they belong to. A straight quote doesn't say which one that is.
    bool CanLineEndBetween(char32_t left, char32_t right) {
        if (!IsChineseJapaneseOrKorean(left) && !IsChineseJapaneseOrKorean(right))
            return false;

        constexpr std::u32string_view NeverFirst    = U"、。，．！？：；・）］｝｠」』】〉》〕〗〙〛〞〟々〻ゝゞヽヾ％｡､｣･ﾞﾟ’”»›…‥,.!?:;)]}%";
        constexpr std::u32string_view NeverLast     = U"（［｛｟「『【〈《〔〖〘〚〝｢‘“«‹([{";
        constexpr std::u32string_view StraightQuote = U"\"'";

        auto isOneOf = [](char32_t letter, std::u32string_view letters) { return letters.find(letter) != std::u32string_view::npos; };
        if (isOneOf(left, StraightQuote) || isOneOf(right, StraightQuote))
            return false;

        return !isOneOf(right, NeverFirst) && !IsCombiningMark(right) && !isOneOf(left, NeverLast);
    }
}
