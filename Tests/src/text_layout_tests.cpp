#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <map>

#include <Asset/AssetTypes.h>
#include <Core/EngineAssets.h>
#include <Graphics/TextLayout.h>
#include <Prompts/InputPrompts.h>

#include "error_log.h"
#include "placed_words.h"

using namespace Thane;

namespace {
    struct Page {
        Ref<Font> Letters = CreateRef<Font>();
        TextParams Params;

        Page(TextOverflow overflow = TextOverflow::Grow, uint32_t maxLines = 0, float maxWidth = 0.0f) {
            AssetTypes::RegisterEngineTypes();
            Params.RichText = true;
            Params.Overflow = overflow;
            Params.MaxLines = maxLines;
            Params.MaxWidth = maxWidth;
        }

        TextLayout Lay(const std::string& text) const { return LayoutText(text, *Letters, Params); }

        size_t CountPictures(const std::string& text) const { return Lay(text).Prompts.size(); }

        std::string GetWords(const std::string& text) const { return GetPlacedWords(Lay(text), *Letters); }
    };
}

TEST_SUITE("Text layout") {
    TEST_CASE("The bounds hold all lines, from the top of the first to the bottom of the last") {
        Page page;
        page.Params.Size = 10.0f;

        AABB2D bounds = page.Lay("{Key.E}{Key.Q}\n{Key.E}").Bounds;
        CHECK(bounds.Min == Vec2f(0.0f, -10.0f));
        CHECK(bounds.Max == Vec2f(20.0f, 10.0f));
        CHECK(bounds.GetSize() == Vec2f(20.0f, 20.0f));
    }

    TEST_CASE("An empty text is one line high") {
        CHECK(Page().Lay("").Bounds.GetSize() == Vec2f(0.0f, 1.0f));
    }

    TEST_CASE("The bounds follow the alignment") {
        Page page;
        page.Params.Align = TextAlign::Center;
        CHECK(page.Lay("{Key.E}{Key.Q}").Bounds.Min.X == -1.0f);

        page.Params.MaxWidth = 10.0f;
        CHECK(page.Lay("{Key.E}{Key.Q}").Bounds.Min.X == 4.0f);

        page.Params.Align = TextAlign::Right;
        CHECK(page.Lay("{Key.E}{Key.Q}").Bounds.Max.X == 10.0f);
    }

    TEST_CASE("A picture that is higher than its line counts") {
        Page page;
        page.Params.PromptSize = 2.0f;

        AABB2D bounds = page.Lay("{Key.E}").Bounds;
        CHECK(bounds.Min.Y == -0.5f);
        CHECK(bounds.Max.Y == 1.5f);
    }

    TEST_CASE("Spaces at the end of a line don't count, those inside a prompt do") {
        Page page;
        page.Params.MaxWidth = 2.0f;
        page.Params.Align = TextAlign::Right;

        std::vector<PlacedPrompt> prompts = page.Lay("{Key.E}{Key.Q}   {Key.F}  \n  ").Prompts;
        REQUIRE(prompts.size() == 3);
        CHECK(prompts[1].Center.X == 1.5f);
        CHECK(prompts[2].Center.X == 1.5f);
        CHECK(page.Lay("{Key.E}   \n{Key.Q}").Glyphs.empty());
    }

    TEST_CASE("A text that may grow shows all lines, whatever MaxLines says") {
        Page page;
        page.Params.MaxLines = 1;
        CHECK(page.GetWords("one\ntwo") == "onetwo");
        CHECK(page.Lay("one\ntwo").LetterSize == 1.0f);
    }

    TEST_CASE("Dots take the place of the lines that are too many") {
        Page page(TextOverflow::Dots, 2);

        CHECK(page.GetWords("one\ntwo") == "onetwo");
        CHECK(page.GetWords("one\ntwo\nthree") == "onetwo...");
        CHECK(page.GetWords("one\ntwo  \nthree") == "onetwo...");
        CHECK(page.Lay("one\ntwo\nthree").Bounds.GetSize().Y == 2.0f);
    }

    TEST_CASE("Nothing is cut when only empty lines are too many") {
        Page page(TextOverflow::Dots, 1);

        CHECK(page.GetWords("one\n \n") == "one");
        CHECK(page.GetWords("one\n\ntwo") == "one...");
        CHECK(page.GetWords("\ntwo") == "...");
    }

    TEST_CASE("A picture is there or not, never a half, and the last line takes what fits") {
        Page page(TextOverflow::Dots, 1, 2.5f);

        CHECK(page.CountPictures("{Key.E} {Key.Q}") == 2);
        CHECK(page.GetWords("{Key.E} {Key.Q}") == " ");
        CHECK(page.CountPictures("{Key.E} {Key.Q} {Key.F}") == 2);
        CHECK(page.GetWords("{Key.E} {Key.Q} {Key.F}") == " ...");
        CHECK(page.CountPictures("{Key.E}{Key.Q}{Key.F}") == 2);
    }

    TEST_CASE("The dots look like the text before them") {
        Page page(TextOverflow::Dots, 1);

        std::vector<PlacedGlyph> glyphs = page.Lay("a[b][color=#ff0000]b[/color][/b]\nc").Glyphs;
        REQUIRE(glyphs.size() == 5);
        CHECK(glyphs[4].Bold);
        CHECK(glyphs[4].Color == glyphs[1].Color);
    }

    TEST_CASE("Shrinking stops at the largest size that fits") {
        Page page(TextOverflow::Shrink, 1, 15.0f);
        page.Params.Size = 10.0f;

        CHECK(page.Lay("{Key.E}").LetterSize == 10.0f);

        TextLayout layout = page.Lay("{Key.E} {Key.Q}");
        CHECK(layout.LetterSize == doctest::Approx(7.5f).epsilon(0.001));
        CHECK(layout.Bounds.GetSize().X <= 15.0f);
        CHECK(layout.Prompts.size() == 2);
        CHECK(layout.Glyphs.size() == 1);

        page.Params.MaxLines = 2;
        CHECK(page.Lay("{Key.E} {Key.Q}").LetterSize == 10.0f);
    }

    TEST_CASE("What is too long at the smallest size gets dots") {
        Page page(TextOverflow::Shrink, 1, 15.0f);
        page.Params.Size = 10.0f;
        page.Params.MinSize = 8.0f;

        TextLayout layout = page.Lay("{Key.E} {Key.Q}");
        CHECK(layout.LetterSize == 8.0f);
        CHECK(layout.Prompts.size() == 1);
        CHECK(layout.Glyphs.size() == 3);

        page.Params.MinSize = 20.0f;
        CHECK(page.Lay("{Key.E} {Key.Q}").LetterSize == 10.0f);
    }

    TEST_CASE("A text with too many line breaks doesn't shrink, because no size helps") {
        Page page(TextOverflow::Shrink, 1);

        CHECK(page.Lay("one\ntwo").LetterSize == 1.0f);
        CHECK(page.GetWords("one\ntwo") == "one...");
    }

    TEST_CASE("A single word that is too wide shrinks too") {
        Page page(TextOverflow::Shrink, 0, 15.0f);
        page.Params.Size = 20.0f;

        for (uint32_t maxLines : { 0, 1 }) {
            page.Params.MaxLines = maxLines;
            CHECK(page.Lay("{Key.E}").LetterSize == doctest::Approx(15.0f).epsilon(0.001));
            CHECK(page.CountPictures("{Key.E}") == 1);
        }
    }

    TEST_CASE("With too many line breaks, it shrinks until the lines that are shown fit") {
        Page page(TextOverflow::Shrink, 1, 15.0f);
        page.Params.Size = 20.0f;

        CHECK(page.Lay("{Key.E}\nx").LetterSize == doctest::Approx(15.0f).epsilon(0.001));
        CHECK(page.CountPictures("{Key.E}\nx") == 1);
        CHECK(page.GetWords("{Key.E}\nx") == "...");
    }

    TEST_CASE("As many lines as fit in the height are shown") {
        Page page(TextOverflow::Dots);
        page.Params.Size = 10.0f;
        page.Params.MaxHeight = 25.0f;

        CHECK(page.GetWords("one\ntwo\n") == "onetwo");
        CHECK(page.GetWords("one\ntwo\nthree") == "onetwo...");

        page.Params.MaxLines = 1;
        CHECK(page.GetWords("one\ntwo\nthree") == "one...");

        page.Params.MaxHeight = 5.0f;
        CHECK(page.GetWords("one") == "one");

        page.Params.Overflow = TextOverflow::Grow;
        CHECK(page.GetWords("one\ntwo\nthree") == "onetwothree");
    }

    TEST_CASE("A picture that is higher than its line needs more of the height") {
        Page page(TextOverflow::Dots);
        page.Params.PromptSize = 2.0f;
        page.Params.MaxHeight = 2.0f;

        CHECK(page.GetWords("one\ntwo") == "onetwo");
        CHECK(page.GetWords("{Key.E}\ntwo") == "...");

        page.Params.MaxHeight = 2.5f;
        CHECK(page.GetWords("{Key.E}\ntwo") == "two");
    }

    TEST_CASE("Smaller letters have room for more lines in the same height") {
        Page page(TextOverflow::Shrink);
        page.Params.Size = 10.0f;
        page.Params.MaxHeight = 25.0f;

        CHECK(page.Lay("one\ntwo").LetterSize == 10.0f);
        CHECK(page.Lay("one\ntwo\nthree\nfour\nfive").LetterSize == doctest::Approx(5.0f).epsilon(0.001));
        CHECK(page.GetWords("one\ntwo\nthree") == "onetwothree");

        page.Params.MinSize = 9.0f;
        CHECK(page.GetWords("one\ntwo\nthree") == "onetwo...");
    }
}

TEST_SUITE("Text layout with a real font") {
    struct PageWithLetters : Page {
        PageWithLetters(TextOverflow overflow = TextOverflow::Grow, uint32_t maxLines = 0, float maxWidth = 0.0f) : Page(overflow, maxLines, maxWidth) { Letters = Font::GetDefault(); }

        float GetKerning(char left, char right) const { return Font::GetKerning(*Letters->GetOwnGlyph(left), *Letters->GetOwnGlyph(right)); }

        float Measure(const std::string& letters) const {
            float width = 0.0f;
            for (size_t i = 0; i < letters.size(); i++)
                width += Letters->GetOwnGlyph(letters[i])->Advance + (i > 0 ? GetKerning(letters[i - 1], letters[i]) : 0.0f);

            return width * Params.Size;
        }
    };

    TEST_CASE("A font has more than the English letters, and gives the same glyph each time") {
        Ref<Font> font = Font::GetDefault();
        const Glyph* accented = font->GetOwnGlyph(U'é');
        REQUIRE(accented);
        CHECK(accented->Size.Y > font->GetOwnGlyph(U'e')->Size.Y);

        for (char32_t letter = U' '; letter < U'\u0500'; letter++)
            font->GetOwnGlyph(letter);

        CHECK(font->GetOwnGlyph(U'é') == accented);
        CHECK(font->GetOwnGlyph(U'Ж'));
        CHECK_FALSE(font->GetOwnGlyph(U'語'));
        CHECK_FALSE(font->GetOwnGlyph(0xffffffff));
    }

    TEST_CASE("Letters of different fonts have no kerning") {
        Ref<Font> font = Font::GetDefault();
        Ref<Font> same = Font::Create(EngineAssets::Path("fonts/Roboto-Medium.ttf"));
        REQUIRE(same->GetOwnGlyph('V')->Index == font->GetOwnGlyph('V')->Index);

        CHECK(Font::GetKerning(*font->GetOwnGlyph('A'), *font->GetOwnGlyph('V')) < 0.0f);
        CHECK(Font::GetKerning(*font->GetOwnGlyph('A'), *same->GetOwnGlyph('V')) == 0.0f);
    }

    TEST_CASE("A line is as wide as its letters") {
        PageWithLetters page;
        page.Params.Size = 20.0f;

        CHECK(page.Measure("AVword") > 50.0f);
        CHECK(page.Lay("AVword").Bounds.GetSize().X == doctest::Approx(page.Measure("AVword")));
        CHECK(page.Lay("{Key.E}AVword").Bounds.GetSize().X == doctest::Approx(20.0f + page.Measure("AVword")));
    }

    TEST_CASE("A line is as high as the font, and the next one is a line height below") {
        PageWithLetters page;
        page.Params.Size = 20.0f;

        AABB2D one = page.Lay("word").Bounds;
        CHECK(one.Max.Y == doctest::Approx(page.Letters->GetAscent() * 20.0f));
        CHECK(one.GetSize().Y == doctest::Approx(20.0f));
        CHECK(page.Lay("word\nword").Bounds.GetSize().Y == doctest::Approx((1.0f + page.Letters->GetLineHeight()) * 20.0f));
    }

    TEST_CASE("Letters stay in the box for each alignment, whatever spaces follow") {
        PageWithLetters page;
        page.Params.MaxWidth = page.Measure("word");

        for (TextAlign align : { TextAlign::Left, TextAlign::Center, TextAlign::Right }) {
            page.Params.Align = align;
            for (const char* text : { "word", "word      ", "word   word", "word  \nword " }) {
                TextLayout layout = page.Lay(text);
                CHECK(layout.Glyphs[0].Pen.X == doctest::Approx(0.0f));
                CHECK(layout.Bounds.GetSize().X == doctest::Approx(page.Params.MaxWidth));
            }
        }
    }

    TEST_CASE("Each letter of a text is one letter, however many bytes it has") {
        PageWithLetters page;

        for (bool isRichText : { true, false }) {
            page.Params.RichText = isRichText;
            std::vector<PlacedGlyph> glyphs = page.Lay("Größe Ωж").Glyphs;
            REQUIRE(glyphs.size() == 8);
            CHECK(glyphs[2].Glyph == page.Letters->GetOwnGlyph(U'ö'));
            CHECK(glyphs[3].Glyph == page.Letters->GetOwnGlyph(U'ß'));
            CHECK(glyphs[7].Glyph == page.Letters->GetOwnGlyph(U'ж'));
        }

        page.Params.RichText = true;
        CHECK(page.Lay("[b]é[/b][color=#ff0000]ö[/color]").Glyphs.size() == 2);
    }

    TEST_CASE("A letter no font has is a box") {
        PageWithLetters page;
        REQUIRE(page.GetKerning('A', 'V') != 0.0f);

        TextLayout layout = page.Lay("A語V");
        REQUIRE(layout.Glyphs.size() == 3);
        const Glyph* box = layout.Glyphs[1].Glyph;
        CHECK(box->Size.Y > 0.5f);
        CHECK(box->Advance > 0.0f);
        CHECK(page.Lay("訳").Glyphs[0].Glyph == box);
        CHECK(layout.Bounds.GetSize().X == doctest::Approx(page.Measure("A") + box->Advance + page.Measure("V")));
    }

    TEST_CASE("Each byte that isn't UTF-8 is a box, and the text is reported once") {
        PageWithLetters page;
        ErrorLog log;
        const Glyph* box = page.Lay("語").Glyphs[0].Glyph;

        for (int frame = 0; frame < 2; frame++) {
            std::vector<PlacedGlyph> glyphs = page.Lay("Gr\xf6\xdf" "e é").Glyphs;
            REQUIRE(glyphs.size() == 7);
            CHECK(glyphs[2].Glyph == box);
            CHECK(glyphs[3].Glyph == box);
            CHECK(glyphs[4].Glyph == page.Letters->GetOwnGlyph('e'));
        }

        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Gr\\xf6\\xdfe é") != std::string::npos);
    }

    struct NarrowPage : PageWithLetters {
        NarrowPage(float widthInBoxes) : BoxWidth(Lay("語").Bounds.GetSize().X) { Params.MaxWidth = BoxWidth * widthInBoxes; }

        std::vector<size_t> CountLetters(const std::string& text) const {
            std::map<float, size_t, std::greater<float>> lines;
            for (const PlacedGlyph& glyph : Lay(text).Glyphs)
                lines[glyph.Pen.Y]++;

            std::vector<size_t> counts;
            for (const auto& [height, count] : lines)
                counts.push_back(count);

            return counts;
        }

        float BoxWidth;
    };

    using Lines = std::vector<size_t>;

    TEST_CASE("A line breaks between any two Chinese, Japanese or Korean letters") {
        NarrowPage page(3.5f);
        CHECK(page.CountLetters("中文没有空格") == Lines { 3, 3 });
        CHECK(page.CountLetters("ひらがなカタカナ") == Lines { 3, 3, 2 });
        CHECK(page.CountLetters("한국어도됩니다") == Lines { 3, 3, 1 });
        CHECK(page.CountLetters("中文\n没有空格") == Lines { 2, 3, 1 });
        CHECK(page.Lay("中文没有空格").Bounds.GetSize().X == doctest::Approx(page.BoxWidth * 3.0f));
    }

    TEST_CASE("Spaces and other languages between those letters keep their rules") {
        NarrowPage page(3.5f);
        CHECK(page.CountLetters("中文 没有") == Lines { 2, 2 });
        CHECK(page.CountLetters("中文没 有") == Lines { 3, 1 });

        page.Params.MaxWidth = page.BoxWidth + page.Measure("words");
        CHECK(page.CountLetters("中words文") == Lines { 6, 1 });
        CHECK(page.CountLetters("中文words") == Lines { 2, 5 });
    }

    TEST_CASE("No line starts with a closing mark or ends with an open bracket") {
        NarrowPage page(3.5f);
        CHECK(page.CountLetters("中文没。有") == Lines { 2, 3 });
        CHECK(page.CountLetters("中文「没有」") == Lines { 2, 2, 2 });
        CHECK(page.CountLetters("中文没！？") == Lines { 2, 3 });
        CHECK(page.CountLetters("中文没\ufe00。") == Lines { 2, 2 });
    }

    TEST_CASE("Korean breaks at a space, and inside a word that is too long for the line") {
        CHECK(NarrowPage(3.5f).CountLetters("한국어 도") == Lines { 3, 1 });
        CHECK(NarrowPage(3.9f).CountLetters("한국 어도") == Lines { 4, 1 });
    }

    TEST_CASE("A wide space at the end of a line isn't part of any line") {
        NarrowPage page(3.5f);
        page.Params.Align = TextAlign::Right;
        CHECK(page.CountLetters("中文没\u3000有") == Lines { 3, 1 });
        CHECK(page.Lay("中文\u3000").Bounds.GetSize().X == doctest::Approx(page.BoxWidth * 2.0f));
    }

    TEST_CASE("The last line fills up before its dots, and a text shrinks by its lines") {
        NarrowPage page(3.0f);
        page.Params.MaxWidth += page.Measure("...");
        page.Params.MaxLines = 2;
        page.Params.Overflow = TextOverflow::Dots;
        size_t lettersInALine = (size_t)(page.Params.MaxWidth / page.BoxWidth);
        CHECK(page.CountLetters("中文没有空格中文没有空格") == Lines { lettersInALine, 6 });

        page.Params.Overflow = TextOverflow::Shrink;
        TextLayout shrunk = page.Lay("中文没有空格中文没有空格");
        CHECK(shrunk.Glyphs.size() == 12);
        CHECK(shrunk.LetterSize < 1.0f);
        CHECK(page.CountLetters("中文没有空格中文没有空格") == Lines { 6, 6 });
    }

    TEST_CASE("A mark that has no place to go stays, and a letter wider than the line has a line of its own") {
        CHECK(NarrowPage(1.5f).CountLetters("中。。文") == Lines { 3, 1 });
        CHECK(NarrowPage(0.5f).CountLetters("中文没") == Lines { 1, 1, 1 });
    }

    TEST_CASE("A broken word is reported once, whatever number stands beside it") {
        PageWithLetters page;
        ErrorLog log;
        for (int seconds = 0; seconds < 3; seconds++)
            page.Lay("Zeit \xfc" "brig:" + std::to_string(seconds) + "s");

        CHECK(log.Errors.size() == 1);

        page.Lay("Zeit \xfc" "brig, kein Schl\xfcssel");
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("Control characters and marks without a picture draw nothing and take no room") {
        PageWithLetters page(TextOverflow::Dots, 1);
        TextLayout layout = page.Lay("a\r\t\u200b\u00ad\ufeff\ufe0f\U000e0101" "b");
        CHECK(layout.Glyphs.size() == 2);
        CHECK(layout.Bounds.GetSize().X == doctest::Approx(page.Measure("ab")));

        CHECK(page.Lay("word \r\n").Bounds.GetSize().X == doctest::Approx(page.Measure("word")));
        CHECK(page.GetWords("one\r\n\r\n") == "one");
    }

    TEST_CASE("A letter that only the engine's font has comes from there") {
        Ref<Font> english = Font::Create(EngineAssets::Path("../ext/imgui/misc/fonts/ProggyClean.ttf"));
        REQUIRE(english);
        REQUIRE_FALSE(english->GetOwnGlyph(U'Ж'));

        CHECK(english->GetGlyphOrBox(U'a') == english->GetOwnGlyph(U'a'));
        CHECK(english->GetGlyphOrBox(U'Ж') == Font::GetDefault()->GetOwnGlyph(U'Ж'));
    }

    TEST_CASE("Letters of several bytes wrap, get dots and shrink like all others") {
        PageWithLetters page;
        float word = page.Lay("Größe").Bounds.GetSize().X;
        page.Params.MaxWidth = word * 1.5f;
        CHECK(page.Lay("Größe Größe").Bounds.GetSize().X == doctest::Approx(word));
        CHECK(page.Lay("Größe Größe").Glyphs.size() == 10);

        page.Params.MaxLines = 1;
        page.Params.Overflow = TextOverflow::Dots;
        page.Params.MaxWidth = page.Lay("Grö...").Bounds.GetSize().X;
        std::vector<PlacedGlyph> glyphs = page.Lay("Größe").Glyphs;
        REQUIRE(glyphs.size() == 6);
        CHECK(glyphs[2].Glyph == page.Letters->GetOwnGlyph(U'ö'));
        CHECK(glyphs[3].Glyph == page.Letters->GetOwnGlyph(U'.'));

        page.Params.Overflow = TextOverflow::Shrink;
        page.Params.MaxWidth = word * 0.5f;
        TextLayout shrunk = page.Lay("Größe");
        CHECK(shrunk.LetterSize == doctest::Approx(0.5f).epsilon(0.001));
        CHECK(shrunk.Glyphs.size() == 5);
    }

    TEST_CASE("Dots never part a letter from its accent") {
        PageWithLetters page(TextOverflow::Dots, 1);
        const Glyph* accent = page.Letters->GetGlyphOrBox(U'\u0301');

        for (float width = 0.5f; width < 4.0f; width += 0.01f) {
            page.Params.MaxWidth = width;
            std::vector<PlacedGlyph> glyphs = page.Lay("caffe\u0301 e\u0301 caffe\u0301").Glyphs;
            for (size_t i = 0; i < glyphs.size(); i++) {
                bool isLetterWithAccent = glyphs[i].Glyph == page.Letters->GetOwnGlyph('e');
                bool isFollowedByAccent = i + 1 < glyphs.size() && glyphs[i + 1].Glyph == accent;
                CHECK(isLetterWithAccent == isFollowedByAccent);
            }
        }
    }

    TEST_CASE("Without wrapping only a line break starts a line, and each line gets its own dots") {
        PageWithLetters page;
        const float word = page.Measure("Donau");
        page.Params.Wraps = false;
        page.Params.MaxWidth = word * 1.5f;
        CHECK(page.Lay("Donau Donau\nDonau").Bounds.GetSize().X > word * 2.0f);

        page.Params.Overflow = TextOverflow::Dots;
        CHECK(page.GetWords("Donau Donau\nDonau") == "Donau...Donau");

        page.Params.Overflow = TextOverflow::Shrink;
        CHECK(page.Lay("Donau Donau\nDonau").LetterSize < 1.0f);
        CHECK(page.Lay("Donau Donau\nDonau").Bounds.GetSize().X <= page.Params.MaxWidth);
    }

    TEST_CASE("A text that is asked again with the size it got keeps its lines") {
        PageWithLetters page;
        const std::string text = "Some words that go on, and AV fill a few lines";

        for (float scale : { 1.0f, 0.3333f, 1.7777f, 7.1234f }) {
            for (TextAlign align : { TextAlign::Left, TextAlign::Center, TextAlign::Right }) {
                for (float width = 123.4567f; width < 900.0f; width += 7.7777f) {
                    page.Params = { .Align = align, .Size = 23.4567f, .MaxWidth = width };
                    TextLayout first = page.Lay(text);

                    page.Params.Size *= scale;
                    page.Params.MaxWidth = first.Bounds.GetSize().X * scale;
                    CHECK(page.Lay(text).Bounds.GetSize().Y == doctest::Approx(first.Bounds.GetSize().Y * scale));
                }
            }
        }
    }

    TEST_CASE("Letters are cut anywhere, spaces before the dots go") {
        PageWithLetters page(TextOverflow::Dots, 1);

        std::string text = "Some words in a row";
        for (float width = 2.0f; width < 10.0f; width += 0.05f) {
            page.Params.MaxWidth = width;
            std::string words = page.GetWords(text);
            CHECK(page.Lay(text).Bounds.GetSize().X <= width * 1.001f);
            if (words == text)
                continue;

            REQUIRE(words.size() > 3);
            std::string kept = words.substr(0, words.size() - 3);
            CHECK(words.substr(kept.size()) == "...");
            CHECK(text.find(kept) == 0);
            CHECK(kept.back() != ' ');
        }
    }

    TEST_CASE("A text that may grow breaks a word that is wider than the line where the line ends") {
        PageWithLetters page;
        page.Params.MaxWidth = page.Measure("Donau");

        const std::string text = "a Donaudampfschifffahrt b";
        CHECK(page.Lay(text).Bounds.GetSize().X <= page.Params.MaxWidth * 1.001f);
        CHECK(page.GetWords(text) == "aDonaudampfschifffahrtb");
        CHECK(page.Lay("a Donau b").Bounds.GetSize().Y == doctest::Approx(page.Lay("a\nDonau\nb").Bounds.GetSize().Y));

        page.Params.MaxWidth = page.Measure("n") * 0.5f;
        CHECK(page.Lay("nnn").Bounds.GetSize().X == doctest::Approx(page.Measure("n")));

        page.Params.MaxWidth = TextParams::NoRoom;
        CHECK(page.Lay("nnn").Bounds.GetSize().X == doctest::Approx(page.Measure("nnn")));

        page.Params.MaxWidth = page.Measure("n") * 0.5f;
        page.Params.Wraps = false;
        CHECK(page.Lay("nnn").Bounds.GetSize().X > page.Measure("nn"));
    }

    TEST_CASE("The name of an input without a picture breaks like a word") {
        PageWithLetters page;
        const std::vector<std::string> names = InputCode::GetAllNames();
        const auto hasLongName = [](const std::string& name) {
            const InputCode input = InputCode::FromName(name);
            return !InputPrompts::GetPictureSize(input) && InputPrompts::GetText(input).size() > 6;
        };
        const auto longName = std::find_if(names.begin(), names.end(), hasLongName);
        REQUIRE(longName != names.end());
        CAPTURE(*longName);

        page.Params.MaxWidth = page.Measure("WWW");
        CHECK(page.Lay("{" + *longName + "}").Bounds.GetSize().X <= page.Params.MaxWidth * 1.001f);
    }

    TEST_CASE("No line of a broken word starts with an accent, and a picture stays whole") {
        PageWithLetters page;
        const Glyph* accent = page.Letters->GetGlyphOrBox(U'\u0301');

        page.Params.RichText = true;
        page.Params.MaxWidth = page.Measure("eee");
        const TextLayout layout = page.Lay("e\u0301e\u0301e\u0301e\u0301e\u0301{Key.E}e\u0301");
        for (const PlacedGlyph& glyph : layout.Glyphs)
            CHECK_FALSE((glyph.Glyph == accent && glyph.Pen.X == 0.0f));

        CHECK(layout.Prompts.size() == 1);
        CHECK(layout.Bounds.GetSize().Y > 1.5f);
    }

    TEST_CASE("A word that is wider than the line gets dots, and the next line goes on") {
        PageWithLetters page(TextOverflow::Dots, 0, 3.0f);

        CHECK(page.GetWords("a Donaudampfschifffahrt b").find("... b") == std::string::npos);
        CHECK(page.GetWords("a Donaudampfschifffahrt b").find("...b") != std::string::npos);
        CHECK(page.Lay("a Donaudampfschifffahrt b").Bounds.GetSize().X <= 3.0f);
    }

    TEST_CASE("Shrunk letters fill the lines they may have") {
        PageWithLetters page(TextOverflow::Shrink, 2, 100.0f);
        page.Params.Size = 20.0f;

        std::string text = "A longer text that needs more than two lines";
        TextLayout layout = page.Lay(text);
        CHECK(layout.LetterSize < 20.0f);
        CHECK(layout.Bounds.GetSize().X <= 100.0f);
        CHECK(page.GetWords(text).find("...") == std::string::npos);

        page.Params.Size = layout.LetterSize * 1.01f;
        page.Params.Overflow = TextOverflow::Dots;
        CHECK(page.GetWords(text).find("...") != std::string::npos);
    }

    TEST_CASE("Only as many dots as fit") {
        PageWithLetters page(TextOverflow::Dots, 1);
        float dot = page.Measure(".");

        for (int dots = 0; dots <= 3; dots++) {
            page.Params.MaxWidth = dot * (dots + 0.5f);
            CHECK(page.GetWords("W\nW") == std::string(dots, '.'));
            CHECK(page.Lay("W\nW").Bounds.GetSize().X <= page.Params.MaxWidth);
        }
    }

    TEST_CASE("Text that shrinks fits its box and keeps all letters") {
        PageWithLetters page(TextOverflow::Shrink);
        const std::string text = "Some words that go on, and AV fill a few lines";

        for (float width = 23.4567f; width < 300.0f; width += 3.3333f) {
            page.Params.Size = 30.0f;
            page.Params.MaxWidth = width;
            page.Params.MaxHeight = 47.1234f;

            CHECK(page.GetWords(text).find("...") == std::string::npos);
            CHECK(page.Lay(text).Bounds.GetSize().X <= width);
            CHECK(page.Lay(text).Bounds.GetSize().Y <= page.Params.MaxHeight);

            page.Params.MaxLines = 1;
            CHECK(page.GetWords("Donaudampf AV\nx") == "Donaudampf AV...");
            page.Params.MaxLines = 0;
        }
    }
}
