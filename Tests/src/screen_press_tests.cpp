#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <utility>

#include <Thane.h>
#include <Debugging/Autopilot.h>
#include <ImGui/ImGuiLayer.h>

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
        std::function<void()> WhenLetGo;

    protected:
        bool CanFocus() const override { return true; }
        bool OnDrag(const Vec2f&) override { return TakesDrag; }

        void OnDragEnd() override {
            DragEnds++;
            if (WhenLetGo)
                WhenLetGo();
        }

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
            if (WhenPressed && event.GetEventType() == EventType::MouseButtonPressed)
                WhenPressed();
        }

        void OnDetach() override {
            if (WhenGone)
                WhenGone();
        }

        int Events = 0;
        bool TakesEvents = false;
        std::function<void()> WhenPressed;
        std::function<void()> WhenGone;
    };

    class DebugWindows : public ImGuiLayer {
    public:
        void OnAttach() override {}
        void OnDetach() override {}
        void ShowDockSpace() override {}
        void Begin() override {}
        void End() override {}
        void OnUpdate() override {}
    };

    class Shop : public NativeScript {
    public:
        using NativeScript::AddScreen;

        std::function<void()> WhenGone;

    protected:
        void OnDestroy() override { WhenGone(); }
    };

    class HalfSecond: public SceneTransition {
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

    TEST_CASE("A menu that opens during a plain press ends that one too") {
        Game game;
        Game::MoveTo(10.0f, 10.0f);
        Game::Press();
        const Ref<Page> menu = Game::Push();
        Game::RunFrame();
        menu->Close();
        Game::RunFrame();
        Game::Release();
        CHECK(game.SceneKey->Presses == 0);
        CHECK(Game::Click());
        CHECK(game.SceneKey->Presses == 1);
    }

    TEST_CASE("Closing a state, a screen or a scene ends what is held on it, while the game can still hear it") {
        Game game;
        const Ref<Page> page = Game::Push();
        Key& key = page->AddKey();
        key.TakesDrag = true;
        std::string told;
        key.WhenLetGo = [&] { told += "Let go "; };
        page->WhenGone = [&] { told += "Gone "; };
        Game::RunFrame();
        Game::MoveTo(10.0f, 10.0f);
        Game::Press();

        SUBCASE("Popped") {
            page->Close();
            AppStates::ApplyChanges();
            CHECK(told == "Let go Gone ");
        }
        SUBCASE("Swapped") {
            AppStates::Swap(page, CreateRef<Page>());
            AppStates::ApplyChanges();
            CHECK(told == "Let go Gone ");
        }
        SUBCASE("Its screen") {
            page->GetScreens().GetFromBack()[0]->Close();
            CHECK(told == "Let go ");
        }
        SUBCASE("The scene") {
            page->Close();
            AppStates::ApplyChanges();
            Game::Release();
            game.SceneKey->TakesDrag = true;
            game.SceneKey->WhenLetGo = [&] { told = "Scene"; };
            Game::MoveTo(10.0f, 10.0f);
            Game::Press();
            Scenes::GetCurrent()->OnStop();
            CHECK(told == "Scene");
        }
    }

    TEST_CASE("What is held on the screen of a script ends before OnDestroy") {
        Game game;
        Entity entity = Scenes::GetCurrent()->CreateEntity();
        entity.AddComponent<NativeScriptComponent>().Bind<Shop>();
        Game::RunFrame();
        std::string told;
        Shop& shop = *entity.GetScript<Shop>();
        shop.WhenGone = [&] { told += "Gone "; };
        Key& key = shop.AddScreen().Add<Key>();
        key.Place = Place::BottomRight;
        key.Width = key.Height = 100.0f;
        key.TakesDrag = true;
        key.WhenLetGo = [&] { told += "Let go "; };
        Game::RunFrame();

        Game::MoveTo(950.0f, 530.0f);
        CHECK(Game::Press());
        Scenes::GetCurrent()->RemoveEntity(entity);
        CHECK(told == "Let go Gone ");
    }

    TEST_CASE("In a window of another size than DesignSize a click lands where the widget is drawn") {
        UISettings settings;
        float edge = 0.0f;
        SUBCASE("Smaller") {
            settings.DesignSize = { 3840, 2160 };
            edge = 25.0f;
        }
        SUBCASE("Bigger") {
            settings.DesignSize = { 768, 432 };
            edge = 125.0f;
        }
        SUBCASE("Whole steps") {
            settings.DesignSize = { 768, 432 };
            settings.WholeSteps = true;
            edge = 100.0f;
        }
        REQUIRE(UISettings::Use(settings));

        Game game;
        CHECK(Game::Click(edge - 1.0f, edge - 1.0f));
        CHECK_FALSE(Game::Click(edge + 1.0f, 1.0f));
        CHECK_FALSE(Game::Click(1.0f, edge + 1.0f));
        CHECK(game.SceneKey->Presses == 1);
        UISettings::Use({});
    }

    TEST_CASE("Of two screens the one in front is pressed, and while one is held the other isn't hovered") {
        Game game;
        const Ref<Page> page = Game::Push();
        Key& first = page->AddKey();
        Key& second = page->AddKey();
        bool isFirstInFront = false;
        SUBCASE("The one that was added later") {}
        SUBCASE("The one with the higher Layer") {
            page->GetScreens().GetFromBack()[0]->Layer = 1;
            isFirstInFront = true;
        }
        Key& front = isFirstInFront ? first : second;
        Key& back = isFirstInFront ? second : first;
        back.Offset = { 50.0f, 0.0f };
        Game::RunFrame();
        Game::Click(40.0f, 10.0f);
        CHECK(front.Presses == 1);
        CHECK(back.Presses == 0);

        int hovers = 0;
        back.OnHover = [&](bool) { hovers++; };
        Game::MoveTo(10.0f, 10.0f);
        Game::Press();
        Game::MoveTo(60.0f, 10.0f);
        CHECK(hovers == 0);
        Game::Release();
        Game::MoveTo(60.0f, 10.0f);
        Game::RunFrame();
        CHECK(hovers == 1);
    }

    TEST_CASE("Whoever took the press keeps the mouse, so what the game drags across a button doesn't light it up") {
        Game game;
        int hovers = 0;
        game.SceneKey->OnHover = [&](bool) { hovers++; };
        Game::MoveTo(500.0f, 10.0f);
        CHECK_FALSE(Game::Press());
        Game::MoveTo(10.0f, 10.0f);
        Game::RunFrame();
        CHECK(hovers == 0);

        Game::Release();
        CHECK(hovers == 1);
        CHECK(game.SceneKey->Presses == 0);
        CHECK(Game::Click());
    }

    TEST_CASE("A press on a panel or on what is off leaves that hovered, and lights nothing else up") {
        Game game;
        int pressed = 0, other = 0;
        const Ref<Page> page = Game::Push();
        Key& key = page->AddKey();
        key.IsEnabled = false;
        key.OnHover = [&](bool) { pressed++; };
        SUBCASE("Off") {}
        SUBCASE("A panel") {
            key.IsShown = false;
            Panel& panel = page->AddScreen().Add<Panel>();
            panel.Width = panel.Height = 100.0f;
            panel.Back.Color = Vec4f(1.0f);
            panel.OnHover = [&](bool) { pressed++; };
        }
        Key& beside = page->AddKey();
        beside.Offset = { 100.0f, 0.0f };
        beside.OnHover = [&](bool) { other++; };
        Game::RunFrame();

        Game::MoveTo(10.0f, 10.0f);
        CHECK(Game::Press());
        Game::RunFrame();
        Game::Release();
        Game::RunFrame();
        CHECK(pressed == 1);

        Game::Press();
        Game::MoveTo(60.0f, 10.0f);
        Game::RunFrame();
        CHECK(pressed == 2);
        CHECK(other == 0);
        Game::Release();
        CHECK(other == 1);
        CHECK(beside.Presses == 0);
    }

    TEST_CASE("A press in which a dialog of the system opens is over, though its release never comes") {
        Game game;
        const Ref<Page> page = Game::Push(ActionBlocks::Nothing);
        page->WhenPressed = [] { Game::Send<WindowLostFocusEvent>(); };
        Game::MoveTo(500.0f, 10.0f);
        Game::Press();
        page->WhenPressed = nullptr;
        CHECK(Game::Click());
        CHECK(game.SceneKey->Presses == 1);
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

    TEST_CASE("A lost focus ends a drag, but not while a script plays, whose own focus counts then") {
        Game game;
        game.SceneKey->TakesDrag = true;
        Game::MoveTo(10.0f, 10.0f);
        Game::Press();
        Input::Init();
        Input::SetScripted(true);
        Game::Send<WindowLostFocusEvent>();
        CHECK(game.SceneKey->DragEnds == 0);

        Autopilot::PlayAtOnce("focus lost");
        CHECK(game.SceneKey->DragEnds == 1);
        Input::SetScripted(false);

        Game::MoveTo(10.0f, 10.0f);
        Game::Press();
        Game::Send<WindowLostFocusEvent>();
        CHECK(game.SceneKey->DragEnds == 2);
    }

    TEST_CASE("When the mouse leaves the window nothing is hovered, but what is dragged is still held") {
        Game game;
        int hovers = 0;
        game.SceneKey->OnHover = [&](bool) { hovers++; };
        game.SceneKey->TakesDrag = true;
        Game::MoveTo(10.0f, 10.0f);
        Game::RunFrame();
        CHECK(hovers == 1);

        Game::Press();
        Game::Send<MouseGoneEvent>();
        Game::RunFrame();
        CHECK(hovers == 2);
        CHECK(game.SceneKey->DragEnds == 0);
        Game::Release();
        CHECK(game.SceneKey->DragEnds == 1);
    }

    TEST_CASE("Over a debug window the mouse is over none of the screens") {
        Game game;
        ImGuiContext* context = ImGui::CreateContext();
        int hovers = 0;
        game.SceneKey->OnHover = [&](bool) { hovers++; };
        DebugWindows debug;
        const auto move = [&](bool isOverWindow) {
            ImGui::GetIO().WantCaptureMouse = isOverWindow;
            MouseMovedEvent moved(Vec2f(10.0f, 10.0f));
            debug.OnPlatformEvent(moved);
            AppStates::OnEvent(moved);
            Game::RunFrame();
        };
        move(true);
        CHECK(hovers == 0);
        move(false);
        CHECK(hovers == 1);
        move(true);
        CHECK(hovers == 2);
        ImGui::DestroyContext(context);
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
