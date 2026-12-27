#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "placed_words.h"
#include "text_project.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };

    struct Words : Label {
        using Label::Label;
        using Label::GetLayout;

        std::string Read() const { return GetPlacedWords(GetLayout(), *Thane::Font::GetDefault()); }
        const Thane::Font* GetFont() const { return GetLayout().Glyphs.at(0).Glyph->Owner; }

        TextLayout MakeLayout(const std::string& words, const Thane::Font& font, const TextParams& params) const override {
            Made++;
            return Label::MakeLayout(words, font, params);
        }

        mutable int Made = 0;
    };

    struct Page {
        ~Page() { UISettings::Use({}); }

        Words& Add(const Live<Text>& text, Widget* parent = nullptr) {
            return (parent ? *parent : Window).Add<Words>(text);
        }

        void RunFrame(float width = 1000.0f) {
            Window.Update(0.0f);
            Window.LayOut({ width, 500.0f });
        }

        void DrawFrame(const Words& words, float width = 1000.0f) {
            RunFrame(width);
            words.GetLayout();
        }

        Screen Window;
    };

    struct KnownActions {
        ~KnownActions() { Actions::Reset(); }

        void Use(const std::vector<Action>& actions) {
            Ref<ActionSet> set = CreateRef<ActionSet>();
            for (const Action& action : actions)
                set->Add(action);

            Actions::Reset();
            Actions::AddKnownNames(set);
        }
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

    TEST_CASE("The layout is kept as long as nothing about it changes, also when the label moves") {
        Page page;
        int count = 7;
        Column& column = page.Window.Add<Column>();
        column.Place = Place::Center;
        Words& words = page.Add([&] { return Text("{Count} fish swim here", { { "Count", count } }); }, &column);
        words.Align = TextAlign::Center;
        page.DrawFrame(words, 150.0f);
        page.DrawFrame(words, 150.0f);
        const int made = words.Made;

        for (int frame = 0; frame < 20; frame++) {
            column.Offset = { (float)frame * 0.37f, (float)frame * 1.13f };
            page.DrawFrame(words, 150.0f);
        }
        CHECK(words.Made == made);

        count = 8;
        page.DrawFrame(words, 150.0f);
        CHECK(words.Read().front() == '8');

        words.Text = "9";
        page.DrawFrame(words, 150.0f);
        CHECK(words.Read() == "9");
    }

    TEST_CASE("Inside others, each asks with another room, and all of those are kept") {
        Page page;
        Column& column = page.Window.Add<Column>();
        page.Add("A title that is wider than all below it", &column);
        Column& narrow = column.Add<Column>();
        page.Add("A title wider than the row", &narrow);
        Row& row = narrow.Add<Row>();
        Words& name = page.Add("Music", &row);
        Words& value = page.Add("80 %", &row);

        const auto drawFrame = [&](float width) {
            page.DrawFrame(name, width);
            value.GetLayout();
        };

        drawFrame(1000.0f);
        const int made = name.Made;
        CHECK(made > 3);
        for (int frame = 0; frame < 5; frame++)
            drawFrame(1000.0f);
        CHECK(name.Made == made);
    }

    TEST_CASE("No limit and no room aren't the same") {
        for (TextOverflow overflow : { TextOverflow::Dots, TextOverflow::Shrink }) {
            CAPTURE((int)overflow);
            Page page;
            Words& words = page.Add("Donau Donau Donau");
            words.Size = 20.0f;
            words.Overflow = overflow;

            const auto readFrame = [&](const Size& height) {
                words.Height = height;
                page.DrawFrame(words, 80.0f);
                return std::pair(words.Read(), words.GetLayout().LetterSize);
            };

            const auto whole = readFrame(Size::Content());
            const auto cut = readFrame(0.0f);
            CHECK(cut != whole);
            CHECK(readFrame(Size::Content()) == whole);
            CHECK(readFrame(0.0f) == cut);
        }
    }

    TEST_CASE("Without wrapping, the room still says where a line starts") {
        Page page;
        Words& words = page.Add("Donau");
        words.Width = Size::Fill();
        words.Wraps = false;
        for (TextAlign align : { TextAlign::Center, TextAlign::Right }) {
            words.Align = align;
            page.DrawFrame(words, 300.0f);
            const float start = words.GetLayout().Glyphs[0].Pen.X;
            page.DrawFrame(words, 500.0f);
            const float moved = align == TextAlign::Center ? 100.0f : 200.0f;
            CHECK(words.GetLayout().Glyphs[0].Pen.X == doctest::Approx(start + moved));
        }
    }

    TEST_CASE("A name in braces is a picture only in a rich text, and follows the player's gamepad") {
        TextProject project("    Open: { en: \"Press {Pad.TouchpadPress}\", de: Tippen }\n");
        for (const Text& text : { Text("Press {Pad.TouchpadPress}"), TextID("Open") }) {
            Languages::Set("en");
            Page page;
            Words& words = page.Add(text);
            page.DrawFrame(words);
            CHECK(words.GetLayout().Prompts.empty());

            words.RichText = true;
            InputPrompts::SetGamepadKind(GamepadKind::PlayStation);
            page.DrawFrame(words);
            CHECK(words.GetLayout().Prompts.size() == 1);
            const int made = words.Made;
            page.DrawFrame(words);
            CHECK(words.Made == made);

            InputPrompts::SetGamepadKind(GamepadKind::Switch);
            page.DrawFrame(words);
            CHECK(words.Made > made);

            InputPrompts::SetGamepadKind(GamepadKind::PlayStation);
            Languages::Set("de");
            page.DrawFrame(words);
            CHECK(words.GetLayout().Prompts.empty() == !text.GetID().empty());
            InputPrompts::SetGamepadKind(std::nullopt);
        }
    }

    TEST_CASE("A key that is changed, or moves from one action to the next, is another picture") {
        AssetTypes::RegisterEngineTypes();
        KnownActions actions;
        actions.Use({ { "Jump", { KeyCode::E } }, { "Use" } });

        Page page;
        Words& words = page.Add("{Jump} or {Use}");
        words.RichText = true;
        page.DrawFrame(words);
        REQUIRE(words.GetLayout().Prompts.size() == 1);
        CHECK(words.GetLayout().Prompts[0].Center.X < 20.0f);

        actions.Use({ { "Jump" }, { "Use", { KeyCode::E } } });
        page.DrawFrame(words);
        REQUIRE(words.GetLayout().Prompts.size() == 1);
        CHECK(words.GetLayout().Prompts[0].Center.X > 20.0f);

        actions.Use({ { "Jump" }, { "Use", { KeyCode::Q } } });
        page.DrawFrame(words);
        CHECK(words.GetLayout().Prompts.at(0).Input == KeyCode::Q);
    }

    TEST_CASE("An action that is only known later becomes a picture then") {
        AssetTypes::RegisterEngineTypes();
        ErrorLog errors;
        KnownActions actions;
        Page page;
        Words& words = page.Add(Text("{Later}: {Name}", { { "Name", "Ana" } }));
        words.RichText = true;
        page.DrawFrame(words);
        CHECK(words.Read() == "{Later}: Ana");

        actions.Use({ { "Later", { KeyCode::E } } });
        page.DrawFrame(words);
        CHECK(words.GetLayout().Prompts.size() == 1);
        CHECK(words.Read() == ": Ana");
    }

    TEST_CASE("A text with an ID follows a change of language, also in a rich text") {
        TextProject project("    Continue: { en: Continue, de: Weiter }\n");
        for (bool isRichText : { false, true }) {
            CAPTURE(isRichText);
            Languages::Set("en");

            Page page;
            Words& words = page.Add(TextID("Continue"));
            words.RichText = isRichText;
            page.DrawFrame(words);
            CHECK(words.Read() == "Continue");
            const int made = words.Made;
            page.DrawFrame(words);
            CHECK(words.Made == made);

            Languages::Set("de");
            page.DrawFrame(words);
            CHECK(words.Read() == "Weiter");
        }
    }

    TEST_CASE("When its text table is read again, it has the new words, and one that is typed goes on") {
        TextProject project("    Continue: { en: Continue, de: Weiter }\n");
        Page page;
        Words& words = page.Add(TextID("Continue"));
        Words& typed = page.Add(TextID("Continue"));
        typed.Typewriter = { .LettersPerSecond = 10.0f };
        page.DrawFrame(words);
        page.Window.Update(0.35f);
        CHECK(words.Read() == "Continue");

        const std::filesystem::path file = project.Folder / "assets/texts/Menu.thebble";
        std::string table;
        REQUIRE(LoadFile(file, table));
        table.replace(table.find("en: Continue"), 12, "en: Go on");
        REQUIRE(SaveFile(file, table));
        AssetManager::ReadChangedFiles();

        page.DrawFrame(words);
        CHECK(words.Read() == "Go on");
        CHECK(typed.Read() == "Go on");
        const int made = words.Made;
        page.DrawFrame(words);
        CHECK(words.Made == made);

        std::u32string rest;
        typed.OnLetter = [&](char32_t letter) { rest += letter; };
        page.Window.Update(1.0f);
        CHECK(rest == U"on");
    }

    TEST_CASE("Other fallback fonts, or another file in one, are other letters") {
        TextProject project("");
        const auto fontFile = [](const std::string& name) {
            std::vector<uint8_t> file;
            REQUIRE(LoadFile(std::filesystem::u8path(EngineAssets::Path("../ext/imgui/misc/fonts/" + name)), file));
            return file;
        };

        Ref<FontAsset> own = CreateRef<FontAsset>();
        own->SetFile(fontFile("ProggyClean.ttf"));
        Ref<FontAsset> fallback = CreateRef<FontAsset>();
        fallback->SetFile(fontFile("DroidSans.ttf"));
        REQUIRE(AssetManager::Save(fallback, "Fallback.thebble"));

        Page page;
        Words& words = page.Add("Ж");
        words.Font = own;
        page.DrawFrame(words);
        CHECK(words.GetFont() == Thane::Font::GetDefault().get());

        Thane::Font::UseFallbacks({ fallback->GetID() });
        page.DrawFrame(words);
        Ref<FontAsset> loaded = AssetManager::Load<FontAsset>(fallback->GetID());
        CHECK(words.GetFont() == loaded->GetFont().get());
        const int made = words.Made;
        page.DrawFrame(words);
        CHECK(words.Made == made);

        loaded->SetFile(fontFile("Karla-Regular.ttf"));
        page.DrawFrame(words);
        CHECK(words.GetFont() == Thane::Font::GetDefault().get());
        Thane::Font::UseFallbacks({});
    }
}
