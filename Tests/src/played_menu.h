#pragma once

#include <string>

#include <Thane.h>
#include <UI/HeldKey.h>

#include "app_frame.h"

class MenuPage : public Thane::AppState {
public:
    using AppState::AddScreen;

    static Thane::Button& AddButton(Thane::Screen& screen, const std::string& name, float bottom) {
        Thane::Button& button = screen.Add<Thane::Button>();
        button.SetName(name);
        button.Place = Thane::Place::BottomLeft;
        button.Offset = { 0.0f, bottom };
        button.Width = 200.0f;
        button.Height = 50.0f;

        return button;
    }
};

struct PlayedMenu {
    PlayedMenu() {
        Thane::Actions::Reset();
        Thane::Scenes::Use({ { "Town", [](Thane::Scene&) {} } }, Thane::Scenes::GetID("Town"));
        Thane::Scenes::Start();
        RunFrame();
    }

    ~PlayedMenu() {
        Thane::AppStates::Shutdown();
        Thane::Scenes::Shutdown();
        Thane::Actions::Reset();
    }

    static void RunFrame(int count = 1) {
        constexpr float frame = 1.0f / 60.0f;
        for (int i = 0; i < count; i++)
            RunAppFrame(frame, frame, 5, [](float) {});
    }

    static Ref<MenuPage> Push(Thane::ActionBlocks blocks = Thane::ActionBlocks::Everything) {
        const Ref<MenuPage> page = CreateRef<MenuPage>();
        page->Blocks = blocks;
        Thane::AppStates::Push(page);
        Thane::AppStates::ApplyChanges();

        return page;
    }

    template<typename T>
    static void SendBeforeFrame(T event) {
        Thane::AppStates::OnEvent(event);
        Thane::Actions::OnEvent(event);
    }

    template<typename T>
    static void Send(const T& event) {
        SendBeforeFrame(event);
        RunFrame();
    }

    static void PressAgainBeforeFrame(Thane::KeyCode key) {
        SendBeforeFrame(Thane::KeyReleasedEvent((int)key));
        SendBeforeFrame(Thane::KeyPressedEvent((int)key, 0));
    }

    static void HoldKey(Thane::KeyCode key) { Send(Thane::KeyPressedEvent((int)key, 0)); }
    static void LetGoOfKey(Thane::KeyCode key) { Send(Thane::KeyReleasedEvent((int)key)); }
    static void MoveGamepad(Thane::GamepadCode input, const Thane::Vec2f& amount) { Send(Thane::GamepadInputEvent(0, input, amount)); }

    static void PressKey(Thane::KeyCode key) {
        HoldKey(key);
        LetGoOfKey(key);
    }

    static void PressGamepad(Thane::GamepadCode input) {
        MoveGamepad(input, { 1.0f, 0.0f });
        MoveGamepad(input, { 0.0f, 0.0f });
    }

    static bool HasHighlight(Thane::Screen& screen, const std::string& name) {
        return screen.GetFocus().IsHighlighted(screen.Get<Thane::Button>(name));
    }

    static bool IsPressedByKey(Thane::Screen&, const Thane::Widget& widget) { return Thane::HeldKey::Presses(widget); }
};
