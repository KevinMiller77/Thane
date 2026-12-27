#include <doctest/doctest.h>

#include <functional>
#include <utility>

#include <Thane.h>

#include "app_frame.h"

using namespace Thane;

namespace {
    Str( Town );

    constexpr float s_Frame = 0.25f;

    struct Key : Widget {
        int Presses = 0;
        int DragEnds = 0;
        bool TakesDrag = false;
        std::function<void()> WhenPressed;

    protected:
        bool CanFocus() const override { return true; }
        bool OnDrag(const Vec2f&) override { return TakesDrag; }
        void OnDragEnd() override { DragEnds++; }

        void OnPress() override {
            Presses++;
            if (WhenPressed)
                WhenPressed();
        }
    };

    class Page : public AppState {
    public:
        using AppState::AddScreen;

        Key& AddKey() {
            Key& key = AddScreen().Add<Key>();
            key.Place = Place::TopLeft;
            key.Width = key.Height = 100.0f;
            return key;
        }

        void OnPlatformEvent(Event& event) override {
            Events++;
            if (TakesEvents)
                event.Handle();
        }

        int Events = 0;
        bool TakesEvents = false;
    };

    class HalfSecond : public SceneTransition {
    public:
        HalfSecond() { OutSeconds = InSeconds = 0.5f; }

        void Draw(float covered, const Vec2f& screenSize) override {}
    };

    struct Game {
        Game() {
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene&) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            SceneKey = &Scenes::GetCurrent()->AddScreen().Add<Key>();
            SceneKey->Place = Place::TopLeft;
            SceneKey->Width = SceneKey->Height = 100.0f;
            RunFrame();
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            Actions::Reset();
        }

        static void RunFrame() { RunAppFrame(s_Frame, s_Frame, 5, [](float) {}); }

        static Ref<Page> Push(ActionBlocks blocks = ActionBlocks::Everything) {
            const Ref<Page> page = CreateRef<Page>();
            page->Blocks = blocks;
            AppStates::Push(page);
            AppStates::ApplyChanges();

            return page;
        }

        template<typename T, typename... Args>
        static bool Send(Args&&... args) {
            T event(std::forward<Args>(args)...);
            AppStates::OnEvent(event);

            return event.IsHandled();
        }

        static bool MoveTo(float x, float y) { return Send<MouseMovedEvent>(Vec2f(x, y)); }
        static bool Press() { return Send<MouseButtonPressedEvent>(MouseCode::ButtonLeft); }
        static bool Release() { return Send<MouseButtonReleasedEvent>(MouseCode::ButtonLeft); }

        static bool Click(float x = 10.0f, float y = 10.0f) {
            MoveTo(x, y);
            const bool isTaken = Press();
            Release();

            return isTaken;
        }

        Key* SceneKey = nullptr;
    };
}

TEST_SUITE("Presses on screens") {
    TEST_CASE("The mouse counts in window points from the top left, and a taken press goes to nobody else") {
        Game game;
        CHECK(Game::Click());
        CHECK(game.SceneKey->Presses == 1);
        CHECK(Game::Click(49.0f, 49.0f));
        CHECK(game.SceneKey->Presses == 2);
        CHECK_FALSE(Game::Click(51.0f, 10.0f));
        CHECK_FALSE(Game::Click(10.0f, 51.0f));

        Game::MoveTo(10.0f, 10.0f);
        CHECK(Game::Press());
        CHECK_FALSE(Game::Release());
    }

    TEST_CASE("The state on top is asked first, its screens before itself, and the scene last") {
        Game game;
        const Ref<Page> below = Game::Push(ActionBlocks::Nothing), top = Game::Push(ActionBlocks::SameInputs);
        Key& belowKey = below->AddKey();
        Game::RunFrame();
        Game::MoveTo(10.0f, 10.0f);
        top->Events = below->Events = 0;
        Game::Press();
        CHECK(top->Events == 1);
        CHECK(below->Events == 0);
        Game::Release();
        CHECK(belowKey.Presses == 1);
        CHECK(game.SceneKey->Presses == 0);

        top->TakesEvents = true;
        Game::Click();
        CHECK(belowKey.Presses == 1);

        top->TakesEvents = false;
        Key& topKey = top->AddKey();
        Game::RunFrame();
        Game::Click();
        CHECK(topKey.Presses == 1);
        CHECK(belowKey.Presses == 1);
    }

    TEST_CASE("Below a state that blocks everything, or hides what is below, nothing can be pressed") {
        Game game;
        const Ref<Page> top = Game::Push(ActionBlocks::Nothing);
        SUBCASE("Blocks") { top->Blocks = ActionBlocks::Everything; }
        SUBCASE("Hides") { top->HidesBelow = true; }
        CHECK_FALSE(Game::Click());
        CHECK(game.SceneKey->Presses == 0);

        top->Close();
        Game::RunFrame();
        CHECK(Game::Click());
        CHECK(game.SceneKey->Presses == 1);
    }

    TEST_CASE("A menu that opens while something is held ends it without a click") {
        Game game;
        game.SceneKey->TakesDrag = true;
        Game::MoveTo(10.0f, 10.0f);
        Game::Press();
        Game::Push();
        Game::RunFrame();
        CHECK(game.SceneKey->DragEnds == 1);

        Game::Release();
        CHECK(game.SceneKey->DragEnds == 1);
        CHECK(game.SceneKey->Presses == 0);
    }

    TEST_CASE("While something is held, moves of the mouse are for nobody else") {
        Game game;
        game.SceneKey->TakesDrag = true;
        CHECK_FALSE(Game::MoveTo(10.0f, 10.0f));
        Game::Press();
        CHECK(Game::MoveTo(500.0f, 10.0f));
        Game::Release();
        CHECK_FALSE(Game::MoveTo(10.0f, 10.0f));
    }

    TEST_CASE("While a transition blocks actions no press counts, so New game can't be clicked twice") {
        Game game;
        const Ref<HalfSecond> transition = CreateRef<HalfSecond>();
        SUBCASE("Blocking") { transition->BlocksActions = true; }
        SUBCASE("Not blocking") { transition->BlocksActions = false; }
        Scenes::SetTransition(transition);
        game.SceneKey->WhenPressed = [] { Scenes::Switch(Str::Town); };
        Game::Click();
        CHECK(Scenes::IsSwitching());
        Game::RunFrame();

        game.SceneKey->WhenPressed = nullptr;
        CHECK(Game::Click() == !transition->BlocksActions);
        CHECK(game.SceneKey->Presses == (transition->BlocksActions ? 1 : 2));
    }

    TEST_CASE("A window that loses the focus ends a press, and what debug tools take reaches no screen") {
        Game game;
        Game::MoveTo(10.0f, 10.0f);
        Game::Press();
        Game::Send<WindowLostFocusEvent>();
        Game::Release();
        CHECK(game.SceneKey->Presses == 0);

        Game::MoveTo(10.0f, 10.0f);
        MouseButtonPressedEvent taken(MouseCode::ButtonLeft);
        taken.Handle();
        AppStates::OnEvent(taken);
        Game::Release();
        CHECK(game.SceneKey->Presses == 0);
        CHECK(Game::Click());
    }

    TEST_CASE("Opening a state in a click, and closing the one the button is on, both work") {
        Game game;
        const Ref<Page> menu = Game::Push();
        Key& key = menu->AddKey();
        const Ref<Page> next = CreateRef<Page>();
        key.WhenPressed = [&] {
            menu->Close();
            AppStates::Push(next);
        };
        Game::RunFrame();
        CHECK(Game::Click());
        Game::RunFrame();
        CHECK(AppStates::GetFromBottom().size() == 1);
        CHECK(AppStates::GetFromBottom()[0] == next);
        CHECK_FALSE(Game::Click());
    }

    TEST_CASE("A click can stop the whole scene, which deletes the screen the button is on") {
        Game game;
        game.SceneKey->WhenPressed = [] { Scenes::GetCurrent()->OnStop(); };
        CHECK(Game::Click());
        CHECK(Scenes::GetCurrent()->GetScreens().GetFromBack().empty());
        CHECK_FALSE(Game::Click());
    }
}
