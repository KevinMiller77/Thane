#include <doctest/doctest.h>

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Storage/FieldsYAML.h>
#include <UI/UIStyle.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };
    const Vec4f s_Green = { 0.0f, 1.0f, 0.0f, 1.0f };
    const Vec4f s_Blue = { 0.0f, 0.0f, 1.0f, 1.0f };

    Look MakeLook(const Vec4f& back) {
        Look look;
        look.Back.Color = back;
        return look;
    }

    Ref<UIStyle> LoadStyle(const TempFolder& folder, const std::string& data) {
        AssetTypes::Register<UIStyle>();
        REQUIRE(SaveFile(folder / "Dark.thebble", "Thebble: 1\nType: UIStyle\nId: 850c260b-2851-4017-a323-e954d3597aa7\nTypeVersion: 1\nData:\n" + data));

        return AssetFile::Load<UIStyle>(folder / "Dark.thebble");
    }

    bool HasError(const ErrorLog& errors, const std::string& text) {
        return std::any_of(errors.Errors.begin(), errors.Errors.end(), [&](const std::string& error) { return error.find(text) != std::string::npos; });
    }

    template<typename T>
    Ref<T> MakeBroken() {
        Ref<T> asset = CreateRef<T>();
        asset->MarkAsNotLoaded();
        return asset;
    }

    Paint MakeFullPaint() {
        Paint paint;
        paint.Sprite = CreateRef<Sprite>();
        paint.Color = s_Red;
        paint.PixelSize = 2.0f;
        return paint;
    }

    LookPart MakeFullPart() {
        LookPart part;
        part.Back = MakeFullPaint();
        part.Fill = MakeFullPaint();
        part.Padding = { 1.0f, 2.0f };
        part.Size = { 3.0f, 4.0f };
        part.Font = CreateRef<FontAsset>();
        part.TextSize = 5.0f;
        part.TextColor = s_Blue;
        part.Sound = CreateRef<Sound>();
        return part;
    }

    void CheckIsFull(const YAML::Node& saved) {
        CHECK_FALSE(saved.IsNull());
        if (!saved.IsMap())
            return;

        for (const auto& field : saved) {
            CAPTURE(field.first.Scalar());
            CheckIsFull(field.second);
        }
    }

    LookPart Combine(const std::vector<Ref<UIStyle>>& styles, const std::string& name, const std::string& typeName, LookPart Look::* state = nullptr) {
        std::vector<std::string> names = UIStyle::ListNames(name);
        names.push_back(typeName);

        std::vector<LookPart Look::*> states;
        if (state)
            states.push_back(state);

        return UIStyle::CombineLooks(styles, names, states);
    }

    std::string Write(const LookPart& part) { return YAML::Dump(SaveValue(part)); }
}

TEST_SUITE("UIStyle") {
    TEST_CASE("A look comes back from its file, and only what is set is written") {
        AssetTypes::Register<UIStyle>();
        TempFolder folder;
        UIStyle style;

        Look button = MakeLook(s_Red);
        button.Padding = { 24.0f, 12.0f };
        button.Disabled.TextColor = s_Blue;
        button.ChangeSeconds = 0.2f;
        button.Ease = Ease::OutQuad;
        style.SetLook("Button", button);
        style.SetLook("Button.Danger", MakeLook(s_Green));
        REQUIRE(AssetFile::Save(style, folder / "Dark.thebble"));

        std::string text;
        REQUIRE(LoadFile(folder / "Dark.thebble", text));
        CHECK(text.find("Focused") == std::string::npos);
        CHECK(text.find("Sprite") == std::string::npos);

        Ref<UIStyle> loaded = AssetFile::Load<UIStyle>(folder / "Dark.thebble");
        REQUIRE(loaded);
        REQUIRE(loaded->GetLooks().size() == 2);

        const Look& look = loaded->GetLooks().at("Button");
        CHECK(look.Back.Color == s_Red);
        CHECK(look.Padding == Vec2f(24.0f, 12.0f));
        CHECK(look.Disabled.TextColor == s_Blue);
        CHECK(look.ChangeSeconds == 0.2f);
        CHECK(look.Ease == Ease::OutQuad);
        CHECK_FALSE(look.TextSize);
    }

    TEST_CASE("A misspelled field is an error with the file, the look and the closest name") {
        TempFolder folder;
        ErrorLog errors;
        Ref<UIStyle> style = LoadStyle(folder, "  Loks: {}\n  Looks:\n    Button:\n      Focused: { Back: { Colour: [1, 1, 1, 1] } }\n      Padding: [1, 2]\n");
        REQUIRE(style);
        CHECK(style->GetLooks().at("Button").Padding == Vec2f(1.0f, 2.0f));

        REQUIRE(errors.Errors.size() == 2);
        CHECK(errors.Errors[0].find("line 6: Loks isn't known in a UIStyle") != std::string::npos);
        CHECK(errors.Errors[1].find("Dark.Button.Focused.Back has no field \"Colour\" (line 9). Did you mean Color?") != std::string::npos);
    }

    TEST_CASE("A broken file and a look without a name are errors") {
        TempFolder folder;
        ErrorLog errors;
        CHECK_FALSE(LoadStyle(folder, "  Looks: 5\n"));

        UIStyle style;
        style.SetLook("", MakeLook(s_Red));
        CHECK(style.GetLooks().empty());
        CHECK(errors.Errors.size() == 2);
    }

    TEST_CASE("The time of a look and its ease can come from different names, and a time that is none is an error") {
        Look button, danger;
        button.ChangeSeconds = 0.5f;
        button.Ease = Ease::InQuad;
        danger.Ease = Ease::OutBack;
        const Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Button", button);
        style->SetLook("Button.Danger", danger);

        const LookTiming timing = UIStyle::FindTiming({ style }, { "Button.Danger", "Button" });
        CHECK(timing.Seconds == 0.5f);
        CHECK(timing.Ease == Ease::OutBack);
        CHECK_FALSE(UIStyle::FindTiming({ style }, { "Label" }).Seconds);

        for (float seconds : { -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() }) {
            CAPTURE(seconds);
            ErrorLog log;
            button.ChangeSeconds = seconds;
            style->SetLook("Button", button);
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("ChangeSeconds of the look Button") != std::string::npos);
            CHECK(UIStyle::FindTiming({ style }, { "Button" }).Seconds == 0.0f);
        }
    }

    TEST_CASE("Every field of a look is saved, loaded and combined") {
        Look full;
        static_cast<LookPart&>(full) = MakeFullPart();
        full.Focused = full.Pressed = full.Disabled = full.Chosen = MakeFullPart();
        full.ChangeSeconds = 0.5f;
        full.Ease = Ease::InSine;

        const YAML::Node saved = SaveValue(full);
        CheckIsFull(saved);
        for (const std::string& name : GetSavedNames<LookPart>()) {
            CAPTURE(name);
            CHECK(saved[name]);
        }

        Look loaded;
        LoadValue(saved, loaded);
        CHECK(YAML::Dump(SaveValue(loaded)) == YAML::Dump(saved));

        LookPart combined;
        combined.TakeMissingFrom(full);
        CHECK(Write(combined) == Write(full));

        LookPart other = MakeFullPart();
        const std::string before = Write(other);
        other.TakeMissingFrom(full);
        CHECK(Write(other) == before);
    }

    TEST_CASE("An asset that couldn't be loaded counts as not set") {
        const Ref<Sprite> frame = CreateRef<Sprite>(), broken = MakeBroken<Sprite>();
        Ref<UIStyle> style = CreateRef<UIStyle>();
        Look button, danger;
        button.Back.Sprite = frame;
        danger.Back.Sprite = broken;
        style->SetLook("Button", button);
        style->SetLook("Button.Danger", danger);
        CHECK(Combine({ style }, "Button.Danger", "Button").Back.Sprite.Get() == frame);

        button.Back.Sprite = broken;
        style->SetLook("Button", button);
        CHECK_FALSE(Combine({ style }, "Button.Danger", "Button").Back.Sprite.Get());
    }

    TEST_CASE("A color tints a sprite of a weaker look, but not one of a stronger look") {
        Paint plain, frame, tinted;
        plain.Color = s_Red;
        frame.Sprite = CreateRef<Sprite>();
        tinted.Sprite = CreateRef<Sprite>();
        tinted.Color = s_Green;

        const auto combine = [](const std::vector<Paint>& strongestFirst) {
            Paint combined;
            for (const Paint& paint : strongestFirst)
                combined.TakeMissingFrom(paint);
            return combined;
        };

        CHECK_FALSE(combine({ frame, plain }).Color);
        CHECK(combine({ plain, frame }).Color == s_Red);
        CHECK(combine({ frame, tinted }).Color == s_Green);
        CHECK(combine({ frame, plain, tinted }).Color == s_Green);
        CHECK(combine({ Paint(), plain }).Color == s_Red);

        CHECK_FALSE(combine({ frame, combine({ plain, tinted }) }).Color);
        CHECK(combine({ Paint(), combine({ plain, tinted }) }).Color == s_Red);

        Paint broken = plain;
        broken.Sprite = MakeBroken<Sprite>();
        CHECK_FALSE(combine({ frame, broken }).Color);
        CHECK(combine({ broken, frame }).Color == s_Red);
    }

    TEST_CASE("The color of a state tints a stronger sprite, when the look of that state has a sprite too") {
        const Ref<Sprite> own = CreateRef<Sprite>();
        Look button, onlySprite;
        button.Back.Sprite = button.Fill.Sprite = CreateRef<Sprite>();
        button.Back.Color = button.Fill.Color = s_Green;
        button.Disabled.Back.Color = button.Disabled.Fill.Color = s_Blue;
        onlySprite.Back.Sprite = onlySprite.Fill.Sprite = own;

        Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Button", button);
        style->SetLook("Button.Danger", onlySprite);
        style->SetLook("ShopButton", onlySprite);

        LookPart found;
        SUBCASE("A sprite on the widget itself") {
            found.Back.Sprite = found.Fill.Sprite = own;
            found.TakeMissingFrom(Combine({ style }, "", "Button", &Look::Disabled));
        }
        SUBCASE("A named look with only a sprite") { found = Combine({ style }, "Button.Danger", "Button", &Look::Disabled); }
        SUBCASE("A type made from another one") {
            found = Combine({ style }, "", "ShopButton", &Look::Disabled);
            found.TakeMissingFrom(Combine({ style }, "", "Button", &Look::Disabled));
        }

        for (const Paint& paint : { found.Back, found.Fill }) {
            CHECK(paint.Sprite.Get() == own);
            CHECK(paint.Color == s_Blue);
        }
    }

    TEST_CASE("The color of a state without a sprite in its look doesn't tint a stronger sprite") {
        Look button = MakeLook(s_Green), danger;
        button.Disabled.Back.Color = s_Blue;
        danger.Back.Sprite = CreateRef<Sprite>();

        Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Button", button);
        style->SetLook("Button.Danger", danger);
        CHECK_FALSE(Combine({ style }, "Button.Danger", "Button", &Look::Disabled).Back.Color);
    }

    TEST_CASE("A name with nothing after it sets nothing, and everything else stays") {
        TempFolder folder;
        ErrorLog errors;
        Ref<UIStyle> style = LoadStyle(folder, "  Looks:\n    Label:\n    Bar:\n      Focused:\n      TextSize: 3\n    Button:\n      Back:\n      Disabled:\n        Back:\n        TextSize: 4\n      TextColor:\n      Padding: [1, 2]\n");
        REQUIRE(style);
        CHECK(style->GetLooks().size() == 3);
        CHECK(style->GetLooks().at("Bar").TextSize == 3.0f);
        CHECK(style->GetLooks().at("Button").Disabled.TextSize == 4.0f);
        CHECK(style->GetLooks().at("Button").Padding == Vec2f(1.0f, 2.0f));

        style = LoadStyle(folder, "  Looks:\n");
        REQUIRE(style);
        CHECK(style->GetLooks().empty());
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("A look that can't be read, has no name or is there twice loses only itself") {
        TempFolder folder;
        ErrorLog errors;
        Ref<UIStyle> style = LoadStyle(folder, "  Looks:\n    Bar: { Back: { PixelSize: large } }\n    \"\": { TextSize: 1 }\n    ~: { TextSize: 1 }\n    [A, B]: { TextSize: 1 }\n    Button: { TextSize: 2 }\n    Label: 5\n    Button: { TextSize: 3 }\n    Title:\n      TextSize: { Large: 1 }\n");
        REQUIRE(style);
        REQUIRE(style->GetLooks().size() == 1);
        CHECK(style->GetLooks().at("Button").TextSize == 2.0f);

        CHECK(errors.Errors.size() == 7);
        CHECK(HasError(errors, "Dark.thebble, line 7: Bar can't be read, so it isn't used. Back: PixelSize: "));
        for (const char* line : { "8", "9", "10" })
            CHECK(HasError(errors, std::string("line ") + line + ": a look has no name"));

        CHECK(HasError(errors, "line 12: Label can't be read"));
        CHECK(HasError(errors, "line 13: Button is there twice"));
        CHECK(HasError(errors, "line 14: Title can't be read"));
    }

    TEST_CASE("A style that was loaded with a mistake isn't saved, so nothing gets lost") {
        TempFolder folder;
        ErrorLog errors;
        const char* data = "";
        SUBCASE("A broken look") { data = "  Looks:\n    Bar: { TextSize: large }\n    Button: { TextSize: 2 }\n"; }
        SUBCASE("A look without a name") { data = "  Looks:\n    \"\": { TextSize: 1 }\n"; }
        SUBCASE("A look that is there twice") { data = "  Looks:\n    Bar: { TextSize: 1 }\n    Bar: { TextSize: 2 }\n"; }
        SUBCASE("A misspelled field") { data = "  Looks:\n    Bar: { Focused: { Back: { Colour: [1, 1, 1, 1] } } }\n"; }
        SUBCASE("A field that is there twice") { data = "  Looks:\n    Bar: { TextSize: 1, TextSize: 2 }\n"; }
        SUBCASE("A misspelled key of the file") { data = "  Loks: {}\n"; }

        const Ref<UIStyle> style = LoadStyle(folder, data);
        REQUIRE(style);
        const size_t before = errors.Errors.size();
        CHECK(before == 1);
        CHECK_FALSE(AssetFile::Save(*style, folder / "Copy.thebble"));
        CHECK_FALSE(std::filesystem::exists(folder / "Copy.thebble"));
        REQUIRE(errors.Errors.size() == before + 1);
        CHECK(errors.Errors.back().find("can't be saved: it was loaded with mistakes") != std::string::npos);
    }

    TEST_CASE("A style without a mistake is saved again") {
        TempFolder folder;
        const Ref<UIStyle> style = LoadStyle(folder, "  Looks:\n    Label:\n    Bar: { Focused: , Padding: [1, 2], Back: { Color: [1, 0, 0, 1] }, ChangeSeconds: 0.5, Ease: OutQuad }\n");
        REQUIRE(style);
        CHECK(AssetFile::Save(*style, folder / "Copy.thebble"));
    }

    TEST_CASE("What is empty in a file is no mistake, and hides nothing below it") {
        TempFolder folder;
        const char* data = "";
        SUBCASE("An empty field") { data = "  Looks:\n    Bar: { Colour: , TextSize: 2 }\n"; }
        SUBCASE("The same field empty, and below it with a value") { data = "  Looks:\n    Bar:\n      TextSize:\n      TextSize: 2\n"; }
        SUBCASE("Empty looks, and below them the real ones") { data = "  Looks:\n  Looks:\n    Bar: { TextSize: 2 }\n"; }

        ErrorLog errors;
        const Ref<UIStyle> style = LoadStyle(folder, data);
        REQUIRE(style);
        REQUIRE(style->GetLooks().contains("Bar"));
        CHECK(style->GetLooks().at("Bar").TextSize == 2.0f);
        CHECK(AssetFile::Save(*style, folder / "Copy.thebble"));
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("The named look wins, then what it is made from, then the type") {
        Ref<UIStyle> style = CreateRef<UIStyle>();
        Look label = MakeLook(s_Red);
        label.TextSize = 20.0f;
        label.TextColor = s_Red;
        style->SetLook("Label", label);

        Look title;
        title.TextSize = 40.0f;
        style->SetLook("Title", title);
        style->SetLook("Title.Red.Old", MakeLook(s_Blue));

        LookPart found = Combine({ style }, "Title.Red.Old", "Label");
        CHECK(found.Back.Color == s_Blue);
        CHECK(found.TextSize == 40.0f);
        CHECK(found.TextColor == s_Red);
        CHECK_FALSE(found.Padding);

        CHECK(Combine({ style }, "", "Label").TextSize == 20.0f);
        CHECK_FALSE(Combine({ style }, "", "Bar").TextSize);
    }

    TEST_CASE("A state only changes what differs, and the first style wins without hiding a state of the next") {
        Ref<UIStyle> first = CreateRef<UIStyle>(), second = CreateRef<UIStyle>();
        first->SetLook("Button", MakeLook(s_Red));

        Look button = MakeLook(s_Green);
        button.TextSize = 20.0f;
        button.Focused.Back.Color = s_Blue;
        second->SetLook("Button", button);

        CHECK(Combine({ first, second }, "", "Button").Back.Color == s_Red);
        LookPart focused = Combine({ first, second }, "", "Button", &Look::Focused);
        CHECK(focused.Back.Color == s_Blue);
        CHECK(focused.TextSize == 20.0f);
    }

    TEST_CASE("The state counts first: Button.Danger.Focused, Button.Focused, Button.Danger, Button") {
        for (LookPart Look::* state : { &Look::Focused, &Look::Pressed, &Look::Chosen, &Look::Disabled }) {
            Look button = MakeLook(s_Green), danger = MakeLook(s_Red);
            (button.*state).Back.Color = s_Blue;
            danger.TextColor = s_Red;

            Ref<UIStyle> style = CreateRef<UIStyle>();
            style->SetLook("Button", button);
            style->SetLook("Button.Danger", danger);
            CHECK(Combine({ style }, "Button.Danger", "Button").Back.Color == s_Red);

            const LookPart found = Combine({ style }, "Button.Danger", "Button", state);
            CHECK(found.Back.Color == s_Blue);
            CHECK(found.TextColor == s_Red);

            (danger.*state).Back.Color = s_Green;
            style->SetLook("Button.Danger", danger);
            CHECK(Combine({ style }, "Button.Danger", "Button", state).Back.Color == s_Green);
        }
    }

    TEST_CASE("Of several states the first one wins, also when a later style has it, and each adds what the others leave out") {
        Look on, off;
        on.Chosen.Back.Color = s_Green;
        on.Chosen.TextSize = 20.0f;
        off.Disabled.Back.Color = s_Blue;
        off.TextColor = s_Red;

        Ref<UIStyle> first = CreateRef<UIStyle>(), second = CreateRef<UIStyle>();
        first->SetLook("Toggle", on);
        second->SetLook("Toggle", off);

        const LookPart both = UIStyle::CombineLooks({ first, second }, { "Toggle" }, { &Look::Disabled, &Look::Chosen });
        CHECK(both.Back.Color == s_Blue);
        CHECK(both.TextSize == 20.0f);
        CHECK(both.TextColor == s_Red);
        CHECK(UIStyle::CombineLooks({ first, second }, { "Toggle" }, { &Look::Chosen, &Look::Disabled }).Back.Color == s_Green);
    }

    TEST_CASE("Every change gives a style another revision, and no two styles share one") {
        UIStyle one, other;
        CHECK(one.GetRevision() != other.GetRevision());

        uint64_t before = one.GetRevision();
        one.SetLook("Button", MakeLook(s_Red));
        CHECK(one.GetRevision() != before);
        CHECK(one.GetRevision() != other.GetRevision());
    }
}
