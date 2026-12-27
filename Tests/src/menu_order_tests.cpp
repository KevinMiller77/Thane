#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>

#include "played_menu.h"

using namespace Thane;

namespace {
    struct WarningLog {
        WarningLog() {
            Sink = Log::AddSink([this](LogLevel level, const char* text) {
                if (level == LogLevel::Warning && std::string(text).find("nobody gets out") != std::string::npos)
                    Warnings++;
            }, false);
        }

        ~WarningLog() { Log::RemoveSink(Sink); }

        int Warnings = 0;
        uint32_t Sink = 0;
    };

    Ref<ActionSet> MakeSet(const std::string& action, KeyCode key) {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ action, { key } });
        return set;
    }

    Screen& AddMenu(MenuPage& page, const std::string& name) {
        Screen& screen = page.AddScreen(name);
        MenuPage::AddButton(screen, "High", 100.0f);
        MenuPage::AddButton(screen, "Low", 0.0f);

        return screen;
    }
}

TEST_SUITE("Which menu has the keys") {
    TEST_CASE("A menu over another one has them, and on the way back the focus is where it was") {
        PlayedMenu game;
        Screen& menu = AddMenu(*game.Push(), "Menu");
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(menu, "Low"));

        for (ActionBlocks blocks : { ActionBlocks::Everything, ActionBlocks::SameInputs }) {
            const Ref<MenuPage> page = game.Push(blocks);
            Screen& question = AddMenu(*page, "Question");
            game.RunFrame(2);
            CHECK(game.HasHighlight(question, "High"));
            CHECK_FALSE(game.HasHighlight(menu, "Low"));
            game.PressKey(KeyCode::Down);
            CHECK(game.HasHighlight(question, "Low"));

            page->Close();
            game.RunFrame(3);
            CHECK(game.HasHighlight(menu, "Low"));
            game.PressKey(KeyCode::Up);
            CHECK(game.HasHighlight(menu, "High"));
            game.PressKey(KeyCode::Down);
        }
    }

    TEST_CASE("Of the screens of one state the front one has them, as long as keys can do something there") {
        PlayedMenu game;
        const Ref<MenuPage> page = game.Push();
        Screen& menu = AddMenu(*page, "Menu");
        Screen& front = page->AddScreen("Front");
        front.Add<Label>("Only words");
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(menu, "High"));

        int backs = 0;
        front.OnBack = [&] { backs++; };
        game.RunFrame(2);
        CHECK_FALSE(game.HasHighlight(menu, "High"));
        game.PressKey(KeyCode::Down);
        game.PressKey(KeyCode::Escape);
        CHECK(backs == 1);
        front.OnBack = nullptr;
        game.RunFrame(2);
        CHECK(game.HasHighlight(menu, "High"));

        MenuPage::AddButton(front, "Yes", 0.0f);
        game.RunFrame(2);
        CHECK(game.HasHighlight(front, "Yes"));
        CHECK_FALSE(game.HasHighlight(menu, "High"));

        SUBCASE("Closed") { front.Close(); }
        SUBCASE("Hidden") { front.IsShown = false; }
        SUBCASE("Takes no focus any more") { front.TakesFocus = false; }
        game.RunFrame(2);
        CHECK(game.HasHighlight(menu, "High"));
    }

    TEST_CASE("Back goes to the screen with the keys, and never to the menu behind it") {
        PlayedMenu game;
        const Ref<MenuPage> page = game.Push();
        std::vector<std::string> backs;
        Screen& menu = AddMenu(*page, "Menu");
        Screen& front = AddMenu(*page, "Front");
        menu.OnBack = [&] { backs.push_back("Menu"); };
        game.RunFrame(2);
        game.PressKey(KeyCode::Escape);
        front.OnBack = [&] {
            backs.push_back("Front");
            front.Close();
        };
        game.RunFrame(2);
        game.PressKey(KeyCode::Escape);
        game.PressKey(KeyCode::Escape);
        CHECK(backs == std::vector<std::string> { "Front", "Menu" });
    }

    TEST_CASE("Under a state that blocks everything no menu has them, also if that state shows nothing") {
        PlayedMenu game;
        Screen& menu = AddMenu(*game.Push(), "Menu");
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        const Ref<MenuPage> empty = game.Push();
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK_FALSE(game.HasHighlight(menu, "High"));
        CHECK(menu.GetFocus().Get()->GetName() == "High");
    }

    TEST_CASE("A screen of the scene leaves the keys to the game, until it has TakesFocus") {
        PlayedMenu game;
        const Ref<ActionSet> drive = MakeSet("Gas", KeyCode::Up);
        Actions::Push(drive);
        Screen& tools = Scenes::GetCurrent()->AddScreen("Tools");
        MenuPage::AddButton(tools, "High", 100.0f);
        game.RunFrame(2);
        game.HoldKey(KeyCode::Up);
        CHECK(Actions::IsHeld("Gas"));
        game.LetGoOfKey(KeyCode::Up);

        tools.TakesFocus = true;
        game.RunFrame(2);
        game.HoldKey(KeyCode::Up);
        CHECK_FALSE(Actions::IsHeld("Gas"));
        CHECK(game.HasHighlight(tools, "High"));
        game.LetGoOfKey(KeyCode::Up);

        SUBCASE("Off again") { tools.TakesFocus = false; }
        SUBCASE("Nothing to choose any more") { tools.Clear(); }
        SUBCASE("Closed") { tools.Close(); }
        game.RunFrame(2);
        game.HoldKey(KeyCode::Up);
        CHECK(Actions::IsHeld("Gas"));
    }

    TEST_CASE("What the state's own action sets say about a key wins over the menu") {
        PlayedMenu game;
        const Ref<MenuPage> page = CreateRef<MenuPage>();
        page->ActionSets = { MakeSet("Buy", KeyCode::Enter) };
        AppStates::Push(page);
        AppStates::ApplyChanges();
        int clicks = 0;
        Screen& shop = AddMenu(*page, "Shop");
        shop.Get<Button>("High").OnClick = [&] { clicks++; };
        game.RunFrame(2);

        game.PressKey(KeyCode::Down);
        game.HoldKey(KeyCode::Enter);
        CHECK(Actions::IsHeld("Buy"));
        CHECK(clicks == 0);
        game.LetGoOfKey(KeyCode::Enter);
        game.PressGamepad(GamepadCode::South);
        CHECK(clicks == 1);
    }

    TEST_CASE("A set of the state that blocks everything takes from the menu only what it uses itself") {
        PlayedMenu game;
        const Ref<MenuPage> page = CreateRef<MenuPage>();
        page->ActionSets = { MakeSet("Buy", KeyCode::Enter) };
        page->ActionSets[0]->SetBlocks(ActionBlocks::Everything);
        AppStates::Push(page);
        AppStates::ApplyChanges();
        Screen& shop = AddMenu(*page, "Shop");
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(shop, "Low"));
        game.HoldKey(KeyCode::Enter);
        CHECK(Actions::IsHeld("Buy"));
    }

    TEST_CASE("A key pressed before the picture of a question, or of the menu behind it, was there presses nothing") {
        PlayedMenu game;
        const Ref<MenuPage> page = game.Push();
        Screen& menu = AddMenu(*page, "Menu");
        int opened = 0, answered = 0;
        bool isOtherState = false;
        SUBCASE("In the same state") {}
        SUBCASE("In another one") { isOtherState = true; }
        menu.Get<Button>("High").OnClick = [&] {
            opened++;
            const Ref<MenuPage> asking = isOtherState ? game.Push() : page;
            Screen& question = AddMenu(*asking, "Question");
            question.Get<Button>("High").OnClick = [&, asking] {
                answered++;
                isOtherState ? asking->Close() : question.Close();
            };
        };
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);

        int timesInOneFrame = 1;
        SUBCASE("In the next frame") {}
        SUBCASE("In the same frame") { timesInOneFrame = 2; }
        const auto press = [&](int times) {
            for (int i = 0; i < times; i++)
                game.PressAgainBeforeFrame(KeyCode::Enter);
            game.RunFrame();
        };

        for (int i = 1; i <= 2; i++) {
            press(timesInOneFrame);
            CHECK(opened == i);
            press(1);
            CHECK(opened == i);
            CHECK(answered == i - 1);
            game.RunFrame();

            press(timesInOneFrame);
            CHECK(answered == i);
            press(1);
            CHECK(answered == i);
            CHECK(opened == i);
            game.RunFrame();
        }
    }

    TEST_CASE("A question that was added before the menu takes keys, also if the button that opened it is hidden then") {
        PlayedMenu game;
        const Ref<MenuPage> page = game.Push();
        Screen& question = AddMenu(*page, "Question");
        question.Layer = 1;
        question.IsShown = false;
        int answered = 0;
        question.Get<Button>("Low").OnClick = [&] { answered++; };

        Screen& menu = page->AddScreen("Menu");
        Panel& buttons = menu.Add<Panel>();
        buttons.Width = buttons.Height = Size::Fill();
        buttons.Add<Button>("Quit").OnClick = [&] {
            question.IsShown = true;
            buttons.IsShown = false;
        };
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        game.PressKey(KeyCode::Enter);
        game.RunFrame(2);
        CHECK(game.HasHighlight(question, "High"));

        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(question, "Low"));
        game.PressKey(KeyCode::Enter);
        CHECK(answered == 1);
    }

    TEST_CASE("The highlight is there in the first frame of a menu, and only there") {
        PlayedMenu game;
        Look look;
        look.Padding = Vec2f();
        look.Focused.Padding = Vec2f(100.0f, 0.0f);
        const Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook("Button", look);
        const auto addButton = [&](Screen& screen) -> Button& {
            screen.Style = style;
            return screen.Add<Button>("Start");
        };
        const auto isDrawnLit = [](const Button& button) { return button.GetBox().GetSize().X > 200.0f; };

        const Button& start = addButton(game.Push()->AddScreen("Menu"));
        game.RunFrame(2);
        CHECK_FALSE(isDrawnLit(start));
        game.PressKey(KeyCode::Down);
        CHECK(isDrawnLit(start));

        const Button& yes = addButton(game.Push()->AddScreen("Question"));
        game.RunFrame();
        CHECK(isDrawnLit(yes));
        CHECK_FALSE(isDrawnLit(start));
    }

    TEST_CASE("Without an OnBack, Escape and East stay with the game") {
        PlayedMenu game;
        const Ref<ActionSet> pause = MakeSet("Pause", KeyCode::Escape);
        pause->Add({ "Roll", { GamepadCode::East } });
        Actions::Push(pause);
        Screen& tools = Scenes::GetCurrent()->AddScreen("Tools");
        MenuPage::AddButton(tools, "High", 100.0f);
        tools.TakesFocus = true;
        int backs = 0;
        game.RunFrame(2);

        for (bool hasBack : { false, true, false }) {
            tools.OnBack = nullptr;
            if (hasBack)
                tools.OnBack = [&] { backs++; };
            game.RunFrame(2);
            game.HoldKey(KeyCode::Escape);
            CHECK(Actions::IsHeld("Pause") == !hasBack);
            game.LetGoOfKey(KeyCode::Escape);
            game.MoveGamepad(GamepadCode::East, { 1.0f, 0.0f });
            CHECK(Actions::IsHeld("Roll") == !hasBack);
            game.MoveGamepad(GamepadCode::East, { 0.0f, 0.0f });
        }
        CHECK(backs == 2);
    }

    TEST_CASE("Escape on a question without an OnBack reaches the game's own actions, but not the menu behind it") {
        PlayedMenu game;
        Actions::Push(MakeSet("Pause", KeyCode::Escape));
        const Ref<MenuPage> page = CreateRef<MenuPage>();
        page->Blocks = ActionBlocks::SameInputs;
        AppStates::Push(page);
        AppStates::ApplyChanges();

        int backs = 0;
        AddMenu(*page, "Menu").OnBack = [&] { backs++; };
        Screen& question = AddMenu(*page, "Question");
        game.RunFrame(2);
        game.HoldKey(KeyCode::Escape);
        CHECK(Actions::IsHeld("Pause"));
        CHECK(backs == 0);
        game.LetGoOfKey(KeyCode::Escape);

        question.Close();
        game.RunFrame(2);
        game.HoldKey(KeyCode::Escape);
        CHECK_FALSE(Actions::IsHeld("Pause"));
        CHECK(backs == 1);
    }

    TEST_CASE("A question keeps the keys while its buttons are all off or hidden, and what never has any hands them on") {
        PlayedMenu game;
        const Ref<MenuPage> page = game.Push();
        int backs = 0, clicks = 0;
        Screen& menu = AddMenu(*page, "Menu");
        menu.OnBack = [&] { backs++; };
        menu.Get<Button>("High").OnClick = [&] { clicks++; };
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(menu, "High"));

        Screen& front = page->AddScreen("Front");
        Panel& buttons = front.Add<Panel>();
        buttons.Width = buttons.Height = Size::Fill();
        Button& yes = buttons.Add<Button>("Yes");
        yes.SetName("Yes");
        bool keepsKeys = true;
        SUBCASE("Off") { yes.IsEnabled = false; }
        SUBCASE("Hidden") { yes.IsShown = false; }
        SUBCASE("All of it hidden") { buttons.IsShown = false; }
        SUBCASE("Not to be seen yet") { front.Opacity = 0.0f; }
        SUBCASE("Without any") {
            yes.Remove();
            keepsKeys = false;
        }
        game.RunFrame(2);
        CHECK(game.HasHighlight(menu, "High") == !keepsKeys);
        game.PressKey(KeyCode::Escape);
        game.PressKey(KeyCode::Enter);
        CHECK(backs == (keepsKeys ? 0 : 1));
        CHECK(clicks == (keepsKeys ? 0 : 1));
        if (!keepsKeys)
            return;

        yes.IsEnabled = yes.IsShown = buttons.IsShown = true;
        front.Opacity = 1.0f;
        game.RunFrame(2);
        CHECK(game.HasHighlight(front, "Yes"));
    }

    TEST_CASE("After one menu was used by keys, the next one opens as the mouse left it, if that was used last") {
        PlayedMenu game;
        const Ref<MenuPage> first = game.Push();
        Screen& menu = AddMenu(*first, "Menu");
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(menu, "High"));

        bool usesMouse = false;
        SUBCASE("Keys") {}
        SUBCASE("The mouse moves") {
            game.Send(MouseMovedEvent({ 700.0f, 20.0f }));
            usesMouse = true;
        }
        SUBCASE("The mouse is pressed") {
            game.Send(MouseButtonPressedEvent(MouseCode::ButtonLeft));
            game.Send(MouseButtonReleasedEvent(MouseCode::ButtonLeft));
            usesMouse = true;
        }
        SUBCASE("The mouse moves, and then a key of the game is pressed") {
            game.Send(MouseMovedEvent({ 700.0f, 20.0f }));
            game.PressKey(KeyCode::W);
            usesMouse = true;
        }
        SUBCASE("The mouse is used in the game after the menu was closed, and then a key") {
            first->Close();
            game.RunFrame();
            game.Send(MouseMovedEvent({ 700.0f, 20.0f }));
            game.PressKey(KeyCode::Escape);
            usesMouse = true;
        }
        SUBCASE("A gamepad is in use, and the mouse moves a little") {
            game.PressGamepad(GamepadCode::North);
            game.Send(MouseMovedEvent({ 700.0f, 20.0f }));
        }
        Screen& next = AddMenu(*game.Push(), "Next");
        game.RunFrame(2);
        CHECK(game.HasHighlight(next, "High") == !usesMouse);
    }

    TEST_CASE("A state out of which nobody gets with a gamepad is named once") {
        PlayedMenu game;
        WarningLog log;
        const Ref<MenuPage> page = CreateRef<MenuPage>();
        bool hasWayBack = false, hasButton = false;
        int expected = 0;
        SUBCASE("A trap") { expected = 1; }
        SUBCASE("A way back") { hasWayBack = true; }
        SUBCASE("Something to choose") { hasButton = true; }
        SUBCASE("It lets actions through") { page->Blocks = ActionBlocks::SameInputs; }
        SUBCASE("It has action sets of its own") { page->ActionSets = { MakeSet("Skip", KeyCode::Space) }; }
        AppStates::Push(page);
        AppStates::ApplyChanges();
        game.RunFrame(2);
        CHECK(log.Warnings == 0);

        Screen& screen = page->AddScreen("Trap");
        screen.Add<Label>("Only words");
        if (hasWayBack)
            screen.OnBack = [&] { page->Close(); };
        if (hasButton)
            screen.Add<Button>("Close");
        game.RunFrame(50);
        CHECK(log.Warnings == 0);
        game.RunFrame(120);
        CHECK(log.Warnings == expected);
        if (expected == 0)
            return;

        page->Close();
        game.RunFrame();
        AppStates::Push(page);
        AppStates::ApplyChanges();
        page->AddScreen("Trap").Add<Label>("Only words");
        game.RunFrame(120);
        CHECK(log.Warnings == expected);
    }

    TEST_CASE("A menu that fades in or loads for a moment isn't a trap, but one whose buttons are all turned off is") {
        PlayedMenu game;
        WarningLog log;
        const Ref<MenuPage> page = game.Push();
        Screen& screen = page->AddScreen();
        Button& button = MenuPage::AddButton(screen, "Go on", 0.0f);
        SUBCASE("Fades in") {
            screen.Opacity = 0.0f;
            game.RunFrame(50);
            screen.Opacity = 1.0f;
        }
        SUBCASE("Loads") {
            button.IsShown = false;
            game.RunFrame(50);
            button.IsShown = true;
        }
        game.RunFrame(120);
        CHECK(log.Warnings == 0);
        button.IsEnabled = false;
        game.RunFrame(120);
        CHECK(log.Warnings == 1);
    }
}
