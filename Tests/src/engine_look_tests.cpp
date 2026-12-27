#include <doctest/doctest.h>

#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include <Thane.h>
#include <Asset/AssetFile.h>
#include <Core/EngineAssets.h>

#include "drawn_picture.h"
#include "error_log.h"
#include "focused_page.h"

using namespace Thane;

namespace {
    using Names = std::vector<std::string>;
    using States = std::vector<LookPart Look::*>;

    const Names s_Tab = { "ChoiceTab", "Button" }, s_Arrow = { "ChoiceArrow", "Button" };

    LookPart Combine(const Names& names, const States& states) { return UIStyle::CombineLooks({ UIStyle::GetEngineStyle() }, names, states); }

    bool LooksUnlike(const std::optional<Vec4f>& first, const std::optional<Vec4f>& second) {
        const Vec4f one = first.value_or(Vec4f()), other = second.value_or(Vec4f());
        const auto isUnlike = [&](float a, float b) { return std::abs(a * one.W - b * other.W) > 0.1f; };
        return isUnlike(one.X, other.X) || isUnlike(one.Y, other.Y) || isUnlike(one.Z, other.Z) || std::abs(one.W - other.W) > 0.1f;
    }

    struct SeenButton : Button {
        std::optional<Vec4f> GetBackColor() const { return GetLook().Back.Color; }
    };
}

TEST_SUITE("The engine's looks") {
    TEST_CASE("A red button shows that it has the focus, over the engine's Button and over one of the game") {
        const Vec4f red = { 0.8f, 0.2f, 0.2f, 1.0f }, gold = { 1.0f, 0.9f, 0.5f, 1.0f };
        Look danger, button;
        danger.Back.Color = red;
        button.Back.Color = Vec4f(0.1f, 0.1f, 0.3f, 1.0f);
        button.Focused.Back.Color = gold;

        for (bool hasOwnButton : { false, true }) {
            FocusedPage page;
            const Ref<UIStyle> style = CreateRef<UIStyle>();
            style->SetLook("Button.Danger", danger);
            if (hasOwnButton)
                style->SetLook("Button", button);
            page.Window.Style = style;

            SeenButton& first = page.Window.Add<SeenButton>();
            SeenButton& second = page.Window.Add<SeenButton>();
            first.Style = second.Style = "Button.Danger";
            page.RunFrame();
            page.RunFrame();
            REQUIRE(page.IsHighlighted(first));

            CHECK(first.GetBackColor() == (hasOwnButton ? gold : Combine({ "Button" }, { &Look::Focused }).Back.Color));
            CHECK(second.GetBackColor() == red);
        }
    }

    TEST_CASE("The focus is seen on everything that can have it, whatever else is true of it") {
        const std::vector<Names> all = { { "Button" }, { "Toggle" }, { "Slider" }, { "Choice" }, { "ListItem" }, s_Arrow, s_Tab };
        const std::vector<States> others = { {}, { &Look::Disabled }, { &Look::Chosen }, { &Look::Disabled, &Look::Chosen } };
        for (const Names& names : all) {
            for (const States& without : others) {
                States with = without;
                const bool isOff = !with.empty() && with.front() == &Look::Disabled;
                with.insert(with.begin() + (isOff ? 1 : 0), &Look::Focused);

                CAPTURE(names.front());
                CAPTURE(without.size());
                CHECK(LooksUnlike(Combine(names, with).Back.Color, Combine(names, without).Back.Color));
            }
        }
    }

    TEST_CASE("A press is seen on all kinds of buttons, and its words can be read") {
        for (const Names& names : { Names { "Button" }, s_Arrow, s_Tab }) {
            for (const States& states : { States { &Look::Focused }, States { &Look::Focused, &Look::Chosen } }) {
                States pressed = states;
                pressed.insert(pressed.begin(), &Look::Pressed);

                CAPTURE(names.front());
                const LookPart look = Combine(names, pressed);
                CHECK(LooksUnlike(look.Back.Color, Combine(names, states).Back.Color));
                CHECK(LooksUnlike(look.Back.Color, look.TextColor ? look.TextColor : Combine({ "Label" }, {}).TextColor));
            }
        }
    }

    TEST_CASE("A chosen tab with the focus looks unlike one that is only chosen or only has the focus") {
        CHECK(LooksUnlike(Combine(s_Tab, { &Look::Focused, &Look::Chosen }).Back.Color, Combine(s_Tab, { &Look::Chosen }).Back.Color));
        CHECK(LooksUnlike(Combine(s_Tab, { &Look::Focused, &Look::Chosen }).TextColor, Combine(s_Tab, { &Look::Focused }).TextColor.value_or(Vec4f(1.0f))));
    }

    TEST_CASE("A chosen tab that is off has dim words, and is still seen as the chosen one") {
        const LookPart both = Combine(s_Tab, { &Look::Disabled, &Look::Chosen });
        CHECK(LooksUnlike(both.TextColor, Combine(s_Tab, { &Look::Chosen }).TextColor));
        CHECK(LooksUnlike(both.Back.Color, Combine(s_Tab, { &Look::Disabled }).Back.Color));
    }

    TEST_CASE("What is filled looks unlike when it is off") {
        for (const Names& names : { Names { "ToggleMark" }, Names { "Bar" }, Names { "SliderBar", "Bar" } })
            CHECK(LooksUnlike(Combine(names, { &Look::Disabled }).Fill.Color, Combine(names, {}).Fill.Color));
    }

    TEST_CASE("Its file has no mistakes") {
        AssetTypes::RegisterEngineTypes();
        ErrorLog log;
        CHECK(AssetFile::Load<UIStyle>(std::filesystem::u8path(EngineAssets::Path("ui/Plain.thebble"))));
        CHECK(log.Errors.empty());
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, a button that has only a picture is dimmer when it is off, and so is a sprite in Fill") {
        if (!DrawnPicture::CanDraw())
            return;

        const auto getMiddle = [](bool isOn, bool isFill, std::optional<Vec4f> ownColor, bool hasOwnSprite = false) {
            DrawnPicture picture(8, 8, [&] {
                const Ref<TextureAsset> white = CreateRef<TextureAsset>();
                white->SetFile({ 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 32, 0x28, 255, 255, 255, 255 });

                Look plain, mark;
                plain.Padding = Vec2f();
                plain.Back.Color = Vec4f(0.0f, 0.0f, 0.0f, 1.0f);
                mark.Fill.Sprite = Sprite::Create(white);
                mark.Size = Vec2f(8.0f, 8.0f);
                mark.Padding = Vec2f();
                mark.Disabled.Fill.Color = ownColor;
                if (hasOwnSprite)
                    mark.Disabled.Fill.Sprite = Sprite::Create(white);
                Screen screen;
                screen.Style = CreateRef<UIStyle>();
                screen.Style.Get()->SetLook("Button", plain);
                screen.Style.Get()->SetLook("ToggleMark", mark);

                if (isFill) {
                    Toggle& toggle = screen.Add<Toggle>();
                    toggle.Value = true;
                    toggle.Padding = Vec2f();
                    toggle.IsEnabled = isOn;
                } else {
                    Button& button = screen.Add<Button>();
                    button.IsEnabled = isOn;
                    button.Add<Picture>(Sprite::Create(white)).PixelSize = 8.0f;
                }
                screen.Update(0.0f);
                screen.LayOut({ 8.0f, 8.0f });
                screen.LayOut({ 8.0f, 8.0f });
                screen.Draw(1.0f);
            });
            return picture.GetColor(4, 4).X;
        };
        for (bool isFill : { false, true }) {
            CHECK(getMiddle(true, isFill, std::nullopt) == 1.0f);
            CHECK(getMiddle(false, isFill, std::nullopt) == doctest::Approx(0.35f).epsilon(0.03f));
        }
        CHECK(getMiddle(false, true, Vec4f(0.6f, 0.6f, 0.6f, 1.0f)) == doctest::Approx(0.6f).epsilon(0.03f));
        CHECK(getMiddle(false, true, std::nullopt, true) == 1.0f);
    }
#endif
}
