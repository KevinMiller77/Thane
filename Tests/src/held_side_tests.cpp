#include <doctest/doctest.h>

#include <optional>
#include <vector>

#include <Thane.h>
#include <Core/HeldSide.h>
#include <UI/UIActions.h>

#include "played_menu.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    using Sides = std::vector<Side>;

    const float s_Diagonal = 0.70710678f;
    const Vec2f s_Up = { 0.0f, 1.0f }, s_Right = { 1.0f, 0.0f }, s_UpRight = { s_Diagonal, s_Diagonal };

    Sides ListSteps(const std::vector<Vec2f>& values) {
        HeldSide held;
        Sides steps;
        for (const Vec2f& value : values) {
            if (held.StepsTo(value))
                steps.push_back(*held.Get());
        }

        return steps;
    }

    struct FourButtons : PlayedMenu {
        FourButtons() {
            const char* names[] = { "Low", "LowRight", "High", "HighRight" };
            for (int i = 0; i < 4; i++) {
                Button& button = MenuPage::AddButton(Menu, names[i], (i / 2) * 100.0f);
                button.Offset.X = (i % 2) * 300.0f;
            }
            PressGamepad(GamepadCode::North);
            RunFrame(2);
        }

        void Push(float x, float y) { MoveGamepad(GamepadCode::LeftStick, { x, y }); }
        bool Has(const std::string& name) { return HasHighlight(Menu, name); }

        Screen& Menu = PlayedMenu::Push()->AddScreen();
    };
}

TEST_SUITE("The side a stick is held to") {
    TEST_CASE("It counts once it is clearly on one side, whatever its first light touch said") {
        CHECK(ListSteps({ { 0.12f, 0.11f }, { 0.2f, 0.45f }, { 0.1f, 0.6f }, { 0.0f, 1.0f } }) == Sides { Side::Top });
        CHECK(ListSteps({ { 0.3f, 0.3f }, { 0.45f, 0.45f }, { 0.0f, 0.0f } }).empty());
        CHECK(ListSteps({ { -1.0f, 0.0f }, { -0.45f, 0.0f }, { -1.0f, 0.0f } }) == Sides { Side::Left });
        CHECK(ListSteps({ { 0.0f, -1.0f }, { 0.0f, 0.1f }, { 0.0f, -1.0f } }) == Sides { Side::Bottom, Side::Bottom });
    }

    TEST_CASE("It counts again only when the stronger side has changed") {
        CHECK(ListSteps({ s_Right, { 0.85f, 0.52f }, { 0.87f, 0.5f }, s_Right }) == Sides { Side::Right });
        CHECK(ListSteps({ s_Right, { 0.8f, 0.6f }, { 0.6f, 0.8f }, s_Up }) == Sides { Side::Right, Side::Top });
        CHECK(ListSteps({ s_Right, { -1.0f, 0.0f } }) == Sides { Side::Right, Side::Left });
    }

    TEST_CASE("Held near 45 degrees it stays on its side, as long as the other one isn't clearly stronger") {
        CHECK(ListSteps({ { 0.71f, 0.70f }, { 0.70f, 0.71f }, { 0.71f, 0.70f } }) == Sides { Side::Right });
        CHECK(ListSteps({ { 0.70f, -0.71f }, { 0.71f, -0.70f }, { 0.70f, -0.71f } }) == Sides { Side::Bottom });
        CHECK(ListSteps({ { 0.71f, 0.70f }, { 0.64f, 0.76f } }) == Sides { Side::Right, Side::Top });
        CHECK(ListSteps({ { 0.71f, 0.70f }, { 0.30f, 0.70f } }) == Sides { Side::Right, Side::Top });
    }

    TEST_CASE("Of two keys the new one counts, and letting it go leads back without a step") {
        CHECK(ListSteps({ s_Up, s_UpRight }) == Sides { Side::Top, Side::Right });
        CHECK(ListSteps({ s_Right, s_UpRight }) == Sides { Side::Right, Side::Top });
        CHECK(ListSteps({ s_Up, s_UpRight, s_Up }) == Sides { Side::Top, Side::Right });
        CHECK(ListSteps({ s_Up, s_UpRight, s_Up, s_UpRight }) == Sides { Side::Top, Side::Right, Side::Right });
        CHECK(ListSteps({ s_Up, s_UpRight, s_Right }) == Sides { Side::Top, Side::Right });
    }

    TEST_CASE("In a menu a push 30 degrees off goes one step, and a slow one doesn't go two") {
        FourButtons game;
        game.Push(0.12f, 0.11f);
        game.RunFrame(60);
        CHECK(game.Has("Low"));
        game.Push(0.5f, 0.87f);
        CHECK(game.Has("High"));
        game.RunFrame(20);
        CHECK(game.Has("High"));

        game.Push(0.0f, 0.0f);
        game.Push(0.3f, -0.3f);
        game.RunFrame(60);
        game.Push(0.87f, -0.5f);
        CHECK(game.Has("HighRight"));
        game.Push(0.0f, 0.0f);
    }

    TEST_CASE("In a menu, right pressed while up is held goes right, and what is still held repeats after the delay") {
        FourButtons game;
        game.HoldKey(KeyCode::Up);
        CHECK(game.Has("High"));
        game.HoldKey(KeyCode::Right);
        CHECK(game.Has("HighRight"));
        game.LetGoOfKey(KeyCode::Right);
        game.LetGoOfKey(KeyCode::Up);

        game.Menu.GoesAround = true;
        game.HoldKey(KeyCode::Down);
        CHECK(game.Has("LowRight"));
        game.RunFrame(20);
        CHECK(game.Has("LowRight"));
        game.RunFrame(5);
        CHECK(game.Has("HighRight"));
    }

    TEST_CASE("While up is held, right goes to a slider, and pressed again it changes that") {
        FourButtons game;
        Slider& volume = game.Menu.Add<Slider>();
        volume.Place = Place::BottomLeft;
        volume.Offset = { 600.0f, 100.0f };
        game.RunFrame();
        game.HoldKey(KeyCode::Up);
        game.PressKey(KeyCode::Right);
        CHECK(game.Has("HighRight"));
        game.PressKey(KeyCode::Right);
        CHECK(game.Menu.GetFocus().Get() == &volume);
        CHECK(volume.Value.Get() == 0.0f);
        game.PressKey(KeyCode::Right);
        CHECK(volume.Value.Get() > 0.0f);
    }

    TEST_CASE("With an own set UI in which UIMove doesn't repeat, each press goes one step and holding it none") {
        TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        AssetManager::Open(folder.Path(), "raw");
        const Ref<ActionSet> own = CreateRef<ActionSet>();
        own->SetCodeName("UI");
        for (Action action : UIActions::FindSet()->GetActions()) {
            if (action.Name == "UIMove")
                action.When = {};
            own->Add(action);
        }
        REQUIRE(AssetManager::Save(own, "input/UI.thebble"));

        PlayedMenu game;
        Screen& menu = game.Push()->AddScreen();
        for (const char* name : { "0", "1", "2", "3" })
            MenuPage::AddButton(menu, name, (name[0] - '0') * 100.0f);
        game.PressGamepad(GamepadCode::North);
        game.RunFrame(2);
        game.HoldKey(KeyCode::Up);
        CHECK(game.HasHighlight(menu, "1"));
        game.RunFrame(60);
        CHECK(game.HasHighlight(menu, "1"));
        AssetManager::Open(folder / "missing", "raw");
    }
}
