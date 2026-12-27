#include <doctest/doctest.h>

#include <string_view>

#include <Graphics/LetterKinds.h>

using namespace Thane;

TEST_SUITE("LetterKinds") {
    TEST_CASE("All parts of Unicode with Chinese, Japanese and Korean letters count, and none beside them") {
        for (char32_t letter : { 0x1100, 0x2e80, 0x3001, 0x3042, 0x30a2, 0x3105, 0x3131, 0x3400, 0x4e00, 0x9fff, 0xa960, 0xac00, 0xd7a3, 0xf900, 0xfe30, 0xff00, 0xff71, 0x20000, 0x30000 }) {
            CAPTURE((int)letter);
            CHECK(IsChineseJapaneseOrKorean(letter));
            CHECK(CanLineEndBetween(letter, U'文'));
            CHECK(CanLineEndBetween(U'文', U'語'));
        }

        for (char32_t letter : { 0x20, 0x61, 0xe9, 0x416, 0x10ff, 0x1200, 0x201c, 0x2e7f, 0xd800, 0xfb00, 0xfeff, 0xfff0, 0x1f600 }) {
            CAPTURE((int)letter);
            CHECK_FALSE(IsChineseJapaneseOrKorean(letter));
            CHECK_FALSE(CanLineEndBetween(letter, U'a'));
        }
    }

    TEST_CASE("No line starts with a mark that belongs to the letter before it") {
        for (char32_t mark : std::u32string_view(U"、。，．！？：；・）］｝｠」』】〉》〕〗〙〛〞〟々〻ゝゞヽヾ％｡､｣･ﾞﾟ’”»›…‥,.!?:;)]}%\u3099\u309a\u0301\u302a")) {
            CAPTURE((int)mark);
            CHECK_FALSE(CanLineEndBetween(U'文', mark));
            CHECK(CanLineEndBetween(mark, U'文'));
        }
    }

    TEST_CASE("Thai, Hebrew and Arabic marks belong to the letter before them, and the letters beside them don't") {
        for (char32_t mark : { 0x0591, 0x05b0, 0x05bd, 0x05bf, 0x05c1, 0x05c5, 0x05c7, 0x0610, 0x064b, 0x065f, 0x0670, 0x06d6, 0x06e4, 0x06ed, 0x0e31, 0x0e34, 0x0e3a, 0x0e47, 0x0e4e }) {
            CAPTURE((int)mark);
            CHECK(IsCombiningMark(mark));
        }

        for (char32_t letter : { 0x0590, 0x05be, 0x05c0, 0x05c6, 0x05d0, 0x0627, 0x0640, 0x0660, 0x0671, 0x06dd, 0x06e5, 0x06e9, 0x0e01, 0x0e32, 0x0e33, 0x0e40, 0x0e50 }) {
            CAPTURE((int)letter);
            CHECK_FALSE(IsCombiningMark(letter));
        }
    }

    TEST_CASE("No line ends with an open bracket or quote") {
        for (char32_t mark : std::u32string_view(U"（［｛｟「『【〈《〔〖〘〚〝｢‘“«‹([{")) {
            CAPTURE((int)mark);
            CHECK_FALSE(CanLineEndBetween(mark, U'文'));
            CHECK(CanLineEndBetween(U'文', mark));
        }
    }

    TEST_CASE("A straight quote opens and closes, so a line ends on neither side of it") {
        for (char32_t quote : { U'"', U'\'' }) {
            CHECK_FALSE(CanLineEndBetween(U'文', quote));
            CHECK_FALSE(CanLineEndBetween(quote, U'文'));
        }
    }

    TEST_CASE("Small Japanese letters and the long sound may start a line") {
        for (char32_t letter : std::u32string_view(U"っゃゅょァィャー"))
            CHECK(CanLineEndBetween(U'文', letter));
    }
}
