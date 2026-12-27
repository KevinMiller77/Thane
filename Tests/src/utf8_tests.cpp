#include <doctest/doctest.h>

#include <Utils/UTF8.h>

using namespace Thane;

TEST_SUITE("UTF8") {
    TEST_CASE("Letters of one to four bytes are read") {
        const std::string text = "aé語😀";
        size_t start = 0;

        for (char32_t expected : { U'a', U'é', U'語', U'😀' }) {
            std::optional<UTF8::Letter> letter = UTF8::ReadLetter(text, start);
            REQUIRE(letter);
            CHECK(letter->Value == expected);
            start += letter->ByteCount;
        }

        CHECK(start == text.size());
    }

    TEST_CASE("The first and last letter of each length are read, those just outside aren't") {
        for (const char* text : { "\xc2\x80", "\xdf\xbf", "\xe0\xa0\x80", "\xed\x9f\xbf", "\xee\x80\x80", "\xef\xbf\xbf", "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf" })
            CHECK(UTF8::ReadLetter(text, 0));

        for (const char* text : { "\xc1\xbf", "\xe0\x9f\xbf", "\xed\xa0\x80", "\xed\xbf\xbf", "\xf0\x8f\xbf\xbf", "\xf4\x90\x80\x80", "\xf8\x88\x80\x80\x80", "\xff" })
            CHECK_FALSE(UTF8::ReadLetter(text, 0));
    }

    TEST_CASE("A letter that is cut off or begins in its middle isn't one") {
        for (const char* text : { "\xc3", "\xe8\xaa", "\xc3 ", "\xe8\xaa" "a", "\xa9" })
            CHECK_FALSE(UTF8::ReadLetter(text, 0));
    }

    TEST_CASE("Only the broken bytes are spelled out") {
        CHECK(UTF8::SpellOutBrokenBytes("Größe 語") == "Größe 語");
        CHECK(UTF8::SpellOutBrokenBytes("Gr\xf6\xdf" "e \xe8\xaa") == "Gr\\xf6\\xdfe \\xe8\\xaa");
    }
}
