#include <doctest/doctest.h>

#include <Asset/AssetTypes.h>
#include <Core/PlatformInfo.h>
#include <Graphics/TextLayout.h>

using namespace Thane;

namespace {
    struct Page {
        Font Letters;
        TextParams Params;

        Page() {
            AssetTypes::RegisterEngineTypes();
            Params.RichText = true;
        }

        TextLayout Lay(const std::string& text) const { return LayoutText(text, Letters, Params); }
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
}

#ifdef THN_PLATFORM_MACOS

TEST_SUITE("Text layout on the Mac") {
    struct PageWithLetters : Page {
        PageWithLetters() { Letters = *Font::GetDefault(); }

        float Measure(const std::string& letters) const {
            float width = 0.0f;
            for (size_t i = 0; i < letters.size(); i++)
                width += Letters.GetGlyph(letters[i])->Advance + (i > 0 ? Letters.GetKerning(letters[i - 1], letters[i]) : 0.0f);

            return width * Params.Size;
        }
    };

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
        CHECK(one.Max.Y == doctest::Approx(page.Letters.GetAscent() * 20.0f));
        CHECK(one.GetSize().Y == doctest::Approx(20.0f));
        CHECK(page.Lay("word\nword").Bounds.GetSize().Y == doctest::Approx((1.0f + page.Letters.GetLineHeight()) * 20.0f));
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

    TEST_CASE("Around a letter the font doesn't have, the drawn width is the measured one") {
        PageWithLetters page;
        REQUIRE(page.Letters.GetKerning('A', 'V') != 0.0f);

        TextLayout layout = page.Lay("A\xc3V");
        CHECK(layout.Glyphs[1].Pen.X == doctest::Approx(page.Measure("A")));
        CHECK(layout.Bounds.GetSize().X == doctest::Approx(page.Measure("A") + page.Measure("V")));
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
}

#endif
