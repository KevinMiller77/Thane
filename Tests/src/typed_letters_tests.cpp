#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Asset/AssetTypes.h>
#include <Core/EngineAssets.h>
#include <Graphics/TextLayout.h>

#include "placed_words.h"

using namespace Thane;

namespace {
    struct TypedPage {
        TypedPage() {
            AssetTypes::RegisterEngineTypes();
            Params.RichText = true;
            Params.Size = 10.0f;
        }

        TextLayout Lay(const std::string& text) const { return LayoutText(text, *Letters, Params); }

        std::u32string Read(const std::string& text) const {
            std::u32string letters;
            for (const TypedLetter& typed : Lay(text).Letters)
                letters += typed.Letter;

            return letters;
        }

        Ref<Font> Letters = Font::GetDefault();
        TextParams Params;
    };
}

TEST_SUITE("Letters one by one") {
    TEST_CASE("All letters are told in their order, also spaces, but no line break") {
        TypedPage page;
        CHECK(page.Read("Go on,\nnow") == U"Go on,now");
        CHECK(page.Read("[b]a[/b] [color=#ff0000]b[/color]") == U"a b");
        CHECK(page.Read("") == U"");
        CHECK(page.Read("Gr\u00f6\u00dfe") == U"Gr\u00f6\u00dfe");

        page.Params.RichText = false;
        CHECK(page.Read("[wait=1]a") == U"[wait=1]a");
    }

    TEST_CASE("Each glyph and picture knows its letter, also after a line that wraps") {
        TypedPage page;
        page.Params.MaxWidth = page.Lay("Donau").Bounds.GetSize().X * 1.2f;
        const TextLayout layout = page.Lay("Donau   Donau {Key.E}");
        CHECK(layout.Letters.size() == 15);
        for (const PlacedGlyph& glyph : layout.Glyphs)
            CHECK(glyph.Glyph == page.Letters->GetGlyphOrBox(layout.Letters[glyph.Letter].Letter));
        CHECK(layout.Glyphs.back().Letter >= 12);
        REQUIRE(layout.Prompts.size() == 1);
        CHECK(layout.Prompts[0].Letter == 14);
        CHECK(layout.Letters[14].Letter == PictureLetter);
    }

    TEST_CASE("An accent of its own comes with its letter") {
        TypedPage page;
        const TextLayout layout = page.Lay("e\u0301a");
        CHECK(layout.Letters.size() == 2);
        CHECK(layout.Glyphs.back().Letter == 1);
        CHECK(layout.Glyphs[layout.Glyphs.size() - 2].Letter == 0);
    }

    TEST_CASE("Tags say how long to wait and how fast to go on, and take no room") {
        TypedPage page;
        const TextLayout layout = page.Lay("a[wait=0.5][wait=0.25]b[speed=0.5]c[speed=3]d[/speed]e[/speed]f[wait=2]");
        REQUIRE(layout.Letters.size() == 6);
        CHECK(layout.Letters[0].Wait == 0.0f);
        CHECK(layout.Letters[1].Wait == 0.75f);
        CHECK(layout.Letters[2].Wait == 0.0f);

        const std::vector<float> speeds = { 1.0f, 1.0f, 0.5f, 3.0f, 0.5f, 1.0f };
        for (size_t i = 0; i < speeds.size(); i++)
            CHECK(layout.Letters[i].Speed == speeds[i]);
        CHECK(layout.WaitAtEnd == 2.0f);
        CHECK(layout.Bounds.GetSize() == page.Lay("abcdef").Bounds.GetSize());
    }

    TEST_CASE("A pause at the end of a line counts, although the space there isn't seen") {
        TypedPage page;
        page.Params.MaxWidth = page.Lay("Donau").Bounds.GetSize().X * 1.2f;
        const TextLayout wrapped = page.Lay("Donau[wait=1] Donau");
        CHECK(wrapped.Letters[5].Wait == 1.0f);
        CHECK(page.Lay("Donau[wait=1]\nDonau").Letters[5].Wait == 1.0f);
        CHECK(page.Lay("Donau[wait=1]\n").WaitAtEnd == 1.0f);
    }

    TEST_CASE("A tag with a number that makes no sense stays in the text, as others do") {
        TypedPage page;
        for (const std::string tag : { "[wait=]", "[wait=-1]", "[wait=1s]", "[wait=nan]", "[speed=0]", "[speed=-2]", "[speed=fast]", "[/speed]" })
            CHECK(page.Read(tag) == std::u32string(tag.begin(), tag.end()));
    }

    TEST_CASE("What dots stand for isn't typed, but the dots are") {
        TypedPage page;
        page.Params.Overflow = TextOverflow::Dots;
        page.Params.MaxLines = 1;
        const TextLayout layout = page.Lay("[speed=2]Go[/speed]\n[wait=3]on");
        REQUIRE(layout.Letters.size() == 5);
        CHECK(layout.Letters[4].Letter == U'.');
        CHECK(layout.Letters[4].Speed == 2.0f);
        CHECK(layout.WaitAtEnd == 0.0f);
        CHECK(page.Lay("Go\non[wait=3]").WaitAtEnd == 0.0f);
        CHECK(page.Lay("Go[wait=3]").WaitAtEnd == 3.0f);
    }
}
