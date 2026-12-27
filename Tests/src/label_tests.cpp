#include <doctest/doctest.h>

#include <string>

#include <Thane.h>

#include "placed_words.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };

    struct Words : Label {
        using Label::Label;
        using Label::GetLayout;

        std::string Read() const { return GetPlacedWords(GetLayout(), *Thane::Font::GetDefault()); }
        const Thane::Font* GetFont() const { return GetLayout().Glyphs.at(0).Glyph->Owner; }
    };

    struct Page {
        ~Page() { UISettings::Use({}); }

        Words& Add(const Live<Text>& text) {
            return Window.Add<Words>(text);
        }

        void RunFrame(float width = 1000.0f) {
            Window.Update();
            Window.LayOut({ width, 500.0f });
        }

        Screen Window;
    };

    float GetWidth(const Widget& widget) { return widget.GetBox().GetSize().X; }
    float GetHeight(const Widget& widget) { return widget.GetBox().GetSize().Y; }
}

TEST_SUITE("Label") {
    TEST_CASE("A label is as big as its text, and wraps when there is less room") {
        Page page;
        Words& words = page.Add("Donau Donau");
        words.Size = 20.0f;
        page.RunFrame();
        CHECK(GetHeight(words) == doctest::Approx(20.0f));
        const float width = GetWidth(words);

        page.RunFrame(width * 0.75f);
        CHECK(GetHeight(words) > 39.0f);
        CHECK(GetWidth(words) < width * 0.75f);

        words.Wraps = false;
        page.RunFrame(width * 0.75f);
        CHECK(GetHeight(words) == doctest::Approx(20.0f));
        CHECK(GetWidth(words) == doctest::Approx(width));
    }

    TEST_CASE("The label wins over its look, and the player's TextScale counts for both") {
        Page page;
        Words& words = page.Add("Donau");
        page.RunFrame();
        const float usual = words.GetLayout().LetterSize;
        CHECK(usual > 1.0f);

        UISettings settings;
        settings.TextScale = 2.0f;
        REQUIRE(UISettings::Use(settings));
        page.RunFrame();
        CHECK(words.GetLayout().LetterSize == usual * 2.0f);

        words.Size = 10.0f;
        words.Color = s_Red;
        page.RunFrame();
        CHECK(words.GetLayout().LetterSize == 20.0f);
        CHECK(words.GetLayout().Glyphs[0].Color == s_Red);

        words.Color = std::nullopt;
        page.RunFrame();
        CHECK_FALSE(words.GetLayout().Glyphs[0].Color == s_Red);
    }

    TEST_CASE("A height of its own is the limit, also as MaxHeight. The room of its parent isn't") {
        Page page;
        Words& words = page.Add("Donau Donau Donau Donau");
        words.Size = 20.0f;
        words.Overflow = TextOverflow::Dots;
        page.RunFrame(80.0f);
        CHECK(words.Read() == "DonauDonauDonauDonau");

        words.Height = 45.0f;
        page.RunFrame(80.0f);
        CHECK(words.Read() == "DonauDonau D...");

        words.Height = Size::Content();
        words.MaxHeight = 45.0f;
        page.RunFrame(80.0f);
        CHECK(words.Read() == "DonauDonau D...");

        words.Overflow = TextOverflow::Shrink;
        page.RunFrame(80.0f);
        CHECK(words.Read().find("...") == std::string::npos);
        CHECK(words.GetLayout().LetterSize < 20.0f);
        CHECK(GetHeight(words) <= 45.001f);
    }

    TEST_CASE("With less room than its MaxHeight, only MaxHeight without the padding is the limit") {
        Page page;
        Column& column = page.Window.Add<Column>();
        Words& words = column.Add<Words>("Donau Donau Donau Donau");
        words.Size = 20.0f;
        words.Overflow = TextOverflow::Dots;
        words.MaxHeight = 200.0f;

        for (float room : { 50.0f, 0.0f }) {
            column.Height = room;
            page.RunFrame(80.0f);
            CHECK(words.Read() == "DonauDonauDonauDonau");
        }

        words.MaxHeight = 65.0f;
        words.Padding = Vec2f(0.0f, 10.0f);
        page.RunFrame(80.0f);
        CHECK(words.Read() == "DonauDonau D...");
    }

    TEST_CASE("Its own font wins over the one of its look, and without both it is the engine's") {
        AssetTypes::RegisterEngineTypes();
        const auto openFont = [](const std::string& name) {
            Ref<FontAsset> font = CreateRef<FontAsset>();
            REQUIRE(font->Import(EngineAssets::Path("../ext/imgui/misc/fonts/" + name)));
            return font;
        };

        Page page;
        Words& words = page.Add("Donau");
        page.RunFrame();
        CHECK(words.GetFont() == Thane::Font::GetDefault().get());

        Look look;
        look.Font = openFont("Karla-Regular.ttf");
        page.Window.Style = CreateRef<UIStyle>();
        page.Window.Style.Get()->SetLook("Label", look);
        page.RunFrame();
        CHECK(words.GetFont() == look.Font.Get()->GetFont().get());

        words.Font = openFont("DroidSans.ttf");
        page.RunFrame();
        CHECK(words.GetFont() == words.Font.Get()->GetFont().get());
    }

    TEST_CASE("Too little room for one letter is a limit too") {
        Page page;
        Words& words = page.Add("Donau");
        words.Overflow = TextOverflow::Dots;
        words.Width = 0.0f;
        page.RunFrame();
        CHECK(words.Read().empty());
    }
}
