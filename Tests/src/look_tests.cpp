#include <doctest/doctest.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };
    const Vec4f s_Green = { 0.0f, 1.0f, 0.0f, 1.0f };
    const Vec4f s_Blue = { 0.0f, 0.0f, 1.0f, 1.0f };

    struct Tag : Widget {
        using Widget::GetLook;

        Vec4f GetBackColor() const { return Back.GetOver(GetLook().Back).Color.value_or(Vec4f()); }
    };

    struct Badge : Tag {};

    struct Shelf : Row {
        using Widget::GetLook;
    };

    struct Switch : Tag {
        bool IsOn = false;

    protected:
        bool CanFocus() const override { return true; }
        bool IsChosen() const override { return IsOn; }
    };

    struct Words : Label {
        using Widget::GetLook;
    };

    struct Title : Words {};

    Look MakeTextLook(float size, const Vec4f& color) {
        Look look;
        look.TextSize = size;
        look.TextColor = color;
        return look;
    }

    Ref<UIStyle> MakeStyle(const std::string& name, const Vec4f& back, const Vec4f& backWhenOff = s_Blue) {
        Look look;
        look.Back.Color = back;
        look.Padding = { 10.0f, 5.0f };
        look.Disabled.Back.Color = backWhenOff;

        Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook(name, look);
        return style;
    }

    struct Styled {
        Styled() { UseForGame(MakeStyle("Tag", s_Red)); }
        ~Styled() { UISettings::Use({}); }

        static void UseForGame(const Ref<UIStyle>& style) {
            UISettings settings;
            settings.Style = style;
            REQUIRE(UISettings::Use(settings));
        }

        void RunFrame() {
            Window.Update(0.0f);
            Window.LayOut({ 1000.0f, 500.0f });
        }

        Screen Window;
        Tag& First = Window.Add<Tag>();
    };
}

TEST_SUITE("Looks") {
    TEST_CASE("A widget has the look of its type, and what is set on itself wins") {
        Styled ui;
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Red);
        CheckBox(ui.First, 0.0f, 490.0f, 20.0f, 10.0f);

        ui.First.Back.Color = { 0.0f, 1.0f, 0.0f, 1.0f };
        ui.First.Padding = Vec2f();
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Green);
        CheckBox(ui.First, 0.0f, 500.0f, 0.0f, 0.0f);

        ui.First.Back.Color = std::nullopt;
        ui.First.Padding = std::nullopt;
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Red);
        CheckBox(ui.First, 0.0f, 490.0f, 20.0f, 10.0f);
    }

    TEST_CASE("A color can be a function, which is asked every frame") {
        Styled ui;
        float red = 0.25f;
        ui.First.Back.Color = [&] { return Vec4f(red, 0.0f, 0.0f, 1.0f); };
        ui.RunFrame();
        CHECK(ui.First.GetBackColor().X == 0.25f);

        red = 0.5f;
        ui.RunFrame();
        CHECK(ui.First.GetBackColor().X == 0.5f);
    }

    TEST_CASE("Who is off turns off what is in it") {
        Styled ui;
        Tag& inside = ui.First.Add<Tag>();
        bool isEnabled = true;
        ui.First.IsEnabled = [&] { return isEnabled; };
        ui.RunFrame();
        CHECK(inside.GetBackColor() == s_Red);

        isEnabled = false;
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Blue);
        CHECK(inside.GetBackColor() == s_Blue);
        CHECK(inside.IsEnabled.Get());

        isEnabled = true;
        ui.RunFrame();
        CHECK(inside.GetBackColor() == s_Red);
    }

    TEST_CASE("What is chosen gives that state to its parts, but not to a widget that has a state of its own") {
        Styled ui;
        Look look;
        look.Back.Color = s_Red;
        look.Chosen.Back.Color = s_Green;
        look.Disabled.Back.Color = s_Blue;
        for (const char* name : { "Switch", "Tag" })
            UISettings::GetCurrent().Style.Get()->SetLook(name, look);

        Switch& button = ui.Window.Add<Switch>();
        Tag& part = button.Add<Tag>();
        Switch& other = button.Add<Switch>();
        ui.RunFrame();
        CHECK(part.GetBackColor() == s_Red);

        button.IsOn = true;
        ui.RunFrame();
        CHECK(button.GetBackColor() == s_Green);
        CHECK(part.GetBackColor() == s_Green);
        CHECK(other.GetBackColor() == s_Red);

        button.IsEnabled = false;
        ui.RunFrame();
        CHECK(button.GetBackColor() == s_Blue);
        CHECK(other.GetBackColor() == s_Blue);
    }

    TEST_CASE("A label takes the text look of the widget around it, also in its state") {
        Styled ui;
        Ref<UIStyle> style = CreateRef<UIStyle>();
        Look button = MakeTextLook(20.0f, s_Red);
        button.Disabled.TextColor = s_Blue;
        style->SetLook("Tag", button);
        style->SetLook("Label", MakeTextLook(10.0f, s_Green));
        ui.Window.Style = style;

        Words& inside = ui.First.Add<Row>().Add<Words>();
        Words& beside = ui.Window.Add<Words>();
        ui.RunFrame();
        CHECK(inside.GetLook().TextSize == 20.0f);
        CHECK(inside.GetLook().TextColor == s_Red);
        CHECK(beside.GetLook().TextColor == s_Green);

        ui.First.IsEnabled = false;
        ui.RunFrame();
        CHECK(inside.GetLook().TextSize == 20.0f);
        CHECK(inside.GetLook().TextColor == s_Blue);

        ui.First.IsEnabled = true;
        style->SetLook("Tag", MakeTextLook(30.0f, s_Blue));
        ui.RunFrame();
        CHECK(inside.GetLook().TextSize == 30.0f);
        CHECK(inside.GetLook().TextColor == s_Blue);
    }

    TEST_CASE("A label's own Style and own type win over the text look around it, but the plain Label below them doesn't") {
        Styled ui;
        Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Tag", MakeTextLook(20.0f, s_Red));
        style->SetLook("Label", MakeTextLook(10.0f, s_Green));
        Look large;
        large.TextSize = 40.0f;
        style->SetLook("Label.Large", large);
        style->SetLook("Title", large);
        ui.Window.Style = style;

        Words& named = ui.First.Add<Words>();
        named.Style = "Label.Large";
        Title& title = ui.First.Add<Title>();
        ui.RunFrame();
        for (const Words* label : { &named, (Words*)&title }) {
            CHECK(label->GetLook().TextSize == 40.0f);
            CHECK(label->GetLook().TextColor == s_Red);
        }

        named.Style = "Label";
        ui.RunFrame();
        CHECK(named.GetLook().TextSize == 10.0f);
        CHECK(named.GetLook().TextColor == s_Green);
    }

    TEST_CASE("The font comes from the widget around it too") {
        Styled ui;
        Look around, label;
        around.Font = CreateRef<FontAsset>();
        label.Font = CreateRef<FontAsset>();
        const Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Tag", around);
        style->SetLook("Label", label);
        ui.Window.Style = style;

        Words& inside = ui.First.Add<Words>();
        Words& beside = ui.Window.Add<Words>();
        ui.RunFrame();
        CHECK(inside.GetLook().Font.Get() == around.Font.Get());
        CHECK(beside.GetLook().Font.Get() == label.Font.Get());
    }

    TEST_CASE("The style of a screen lies over the one of the game, and both can change while it is shown") {
        Styled ui;
        ui.Window.Style = MakeStyle("Tag", s_Green);
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Green);

        ui.Window.Style = {};
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Red);

        Ref<UIStyle> game = MakeStyle("Tag", s_Blue);
        Styled::UseForGame(game);
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Blue);

        Look look;
        look.Back.Color = s_Green;
        game->SetLook("Tag", look);
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Green);
    }

    TEST_CASE("The style of the project is found by its ID, also when the game makes it in code after the project was loaded") {
        TempFolder folder;
        ProjectSettings project;
        project.Folder = folder.Path();
        project.RawFolder = "raw";
        project.UI.Style = AssetRef<UIStyle>::WithoutLoading(Thane::GUID::FromName(UIStyle::TypeName, "Game"));
        REQUIRE(project.Save(folder / "Game.thane"));

        Styled ui;
        const ProjectSettings loaded = ProjectSettings::Load(folder / "Game.thane").value();
        REQUIRE(UISettings::Use(loaded.UI));
        REQUIRE(AssetManager::Open(loaded.Folder, loaded.RawFolder));

        ErrorLog errors;
        ui.RunFrame();
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == Vec4f());
        CHECK(errors.Errors.size() == 1);

        REQUIRE(AssetManager::Save(MakeStyle("Tag", s_Red), "Game.thebble"));
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Red);

        UISettings::Use({});
        REQUIRE(UISettings::Use(loaded.UI));
        REQUIRE(AssetManager::Open(loaded.Folder, loaded.RawFolder));
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Red);

        REQUIRE(AssetManager::Save(MakeStyle("Tag", s_Green), "Game.thebble"));
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Green);
        CHECK(errors.Errors.size() == 1);

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("A style that can't be read is one error, and the engine's is used until a good one is saved") {
        TempFolder folder;
        Ref<UIStyle> style = MakeStyle("Tag", s_Red);
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));
        REQUIRE(AssetManager::Save(style, "Game.thebble"));
        const Thane::GUID id = style->GetID();
        style = nullptr;
        REQUIRE(SaveFile(folder / "assets/Game.thebble", "Thebble: 1\nType: UIStyle\nId: " + id.ToString() + "\nCodeName: Game\nTypeVersion: 1\nData:\n  Looks: [Tag]\n"));

        Styled ui;
        UISettings settings;
        settings.Style = AssetRef<UIStyle>::WithoutLoading(id);
        REQUIRE(UISettings::Use(settings));

        ErrorLog errors;
        for (int frame = 0; frame < 3; frame++)
            ui.RunFrame();
        CHECK(errors.Errors.size() == 1);
        CHECK(ui.First.GetBackColor() == Vec4f());

        REQUIRE(AssetManager::Save(MakeStyle("Tag", s_Green), "Game.thebble"));
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Green);
        CHECK(errors.Errors.size() == 1);

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("A name nobody knows is one error with the closest, and the look of the type stays") {
        Styled ui;
        ui.Window.Style = MakeStyle("Tag.Danger", s_Green);
        ui.First.Style = "Tag.Danger";
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Green);

        ErrorLog errors;
        ui.First.Style = "Tag.Dagner";
        ui.Window.Add<Tag>().Style = "Tag.Dagner";
        ui.RunFrame();
        ui.RunFrame();
        CHECK(ui.First.GetBackColor() == s_Red);
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Tag on Screen wants the look Tag.Dagner, which no style has. Did you mean Tag.Danger?") != std::string::npos);
    }

    TEST_CASE("A widget made from another one has the look of that one too, below its own") {
        Styled ui;
        Look shelf, row, panel;
        shelf.Back.Color = s_Green;
        row.Back.Color = s_Red;
        row.Padding = { 3.0f, 4.0f };
        panel.TextSize = 7.0f;
        Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Shelf", shelf);
        style->SetLook("Row", row);
        style->SetLook("Panel", panel);
        ui.Window.Style = style;

        style->SetLook("Tag", shelf);

        Shelf& made = ui.Window.Add<Shelf>();
        Badge& badge = ui.Window.Add<Badge>();
        ui.RunFrame();
        CHECK(made.GetLook().Back.Color == s_Green);
        CHECK(made.GetLook().Padding == Vec2f(3.0f, 4.0f));
        CHECK_FALSE(made.GetLook().TextSize);
        CHECK_FALSE(badge.GetLook().Back.Color);

        Look named;
        named.Back.Color = s_Blue;
        style->SetLook("Named", named);
        made.Style = "Named";
        ui.RunFrame();
        CHECK(made.GetLook().Back.Color == s_Blue);
        CHECK(made.GetLook().Padding == Vec2f(3.0f, 4.0f));
    }

    TEST_CASE("A sprite and the size of its pixels can be set on the widget, the sprite also by a function") {
        Styled ui;
        Look look;
        look.Back.Sprite = CreateRef<Sprite>();
        look.Back.PixelSize = 2.0f;
        ui.Window.Style = CreateRef<UIStyle>();
        ui.Window.Style.Get()->SetLook("Tag", look);
        ui.RunFrame();
        auto getBack = [&] { return ui.First.Back.GetOver(ui.First.GetLook().Back); };
        CHECK(getBack().Sprite.Get() == look.Back.Sprite.Get());
        CHECK(getBack().PixelSize == 2.0f);

        AssetRef<Sprite> shown = CreateRef<Sprite>();
        ui.First.Back.Sprite = [&] { return shown; };
        ui.First.Back.PixelSize = 3.0f;
        ui.RunFrame();
        CHECK(getBack().Sprite.Get() == shown.Get());
        CHECK(getBack().PixelSize == 3.0f);

        shown = CreateRef<Sprite>();
        ui.RunFrame();
        CHECK(getBack().Sprite.Get() == shown.Get());
    }

    TEST_CASE("A widget that removes itself in a function isn't asked for its color") {
        Styled ui;
        bool isAsked = false;
        ui.First.IsEnabled = [&] {
            ui.First.Remove();
            return true;
        };
        ui.First.Back.Color = [&] {
            isAsked = true;
            return s_Red;
        };
        ui.RunFrame();
        CHECK_FALSE(isAsked);
    }

    TEST_CASE("What changes while a widget is hidden counts when it is shown again") {
        Styled ui;
        Tag& inside = ui.First.Add<Tag>();
        ui.RunFrame();
        inside.IsShown = false;
        ui.RunFrame();

        ui.Window.Style = MakeStyle("Tag", s_Green);
        ui.RunFrame();
        inside.IsShown = true;
        ui.RunFrame();
        CHECK(inside.GetBackColor() == s_Green);

        inside.IsShown = false;
        ui.RunFrame();
        ui.First.IsEnabled = false;
        ui.RunFrame();
        inside.IsShown = true;
        ui.RunFrame();
        CHECK(inside.GetBackColor() == s_Blue);
    }

    TEST_CASE("The engine's own style comes last, also for a widget that is off") {
        ErrorLog errors;
        Screen screen;
        Tag& tag = screen.Add<Tag>();
        tag.Style = "Label";
        screen.Update(0.0f);
        screen.LayOut({ 100.0f, 100.0f });
        REQUIRE(tag.GetLook().TextSize);
        REQUIRE(tag.GetLook().TextColor);
        const Vec4f usual = *tag.GetLook().TextColor;

        tag.IsEnabled = false;
        screen.Update(0.0f);
        screen.LayOut({ 100.0f, 100.0f });
        CHECK_FALSE(tag.GetLook().TextColor == usual);

        Look red;
        red.TextColor = s_Red;
        screen.Style = CreateRef<UIStyle>();
        screen.Style.Get()->SetLook("Label", red);
        screen.Update(0.0f);
        screen.LayOut({ 100.0f, 100.0f });
        CHECK(tag.GetLook().TextColor == s_Red);
        CHECK(tag.GetLook().TextSize);
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("A widget without a look and a game without a style are fine") {
        ErrorLog errors;
        Screen screen;
        Tag& tag = screen.Add<Tag>();
        screen.Update(0.0f);
        screen.LayOut({ 100.0f, 100.0f });
        CHECK_FALSE(tag.GetLook().Back.Color);
        CHECK(errors.Errors.empty());
    }
}
