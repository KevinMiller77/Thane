#pragma once

#include <string>

#include <Thane.h>

#include "played_menu.h"

struct PlayedPage : PlayedMenu {
    static Ref<MenuPage> PushAfterGamepad() {
        PressGamepad(Thane::GamepadCode::North);
        return Push();
    }

    static Thane::KeyCode GetArrow(Thane::Side side) {
        switch (side) {
            case Thane::Side::Left: return Thane::KeyCode::Left;
            case Thane::Side::Right: return Thane::KeyCode::Right;
            case Thane::Side::Top: return Thane::KeyCode::Up;
            default: return Thane::KeyCode::Down;
        }
    }

    Thane::Button& AddButton(const std::string& name, float left, float bottom, Thane::Widget* parent = nullptr) {
        Thane::Button& button = (parent ? *parent : Window).Add<Thane::Button>();
        button.SetName(name);
        button.Place = Thane::Place::BottomLeft;
        button.Offset = { left, bottom };
        button.Width = 100.0f;
        button.Height = 50.0f;

        return button;
    }

    Thane::Screen& OpenQuestion() {
        Thane::Screen& question = Page->AddScreen("Question");
        MenuPage::AddButton(question, "Yes", 0.0f);
        RunFrame(2);

        return question;
    }

    void MoveMouse(const Thane::Vec2f& place) {
        const Thane::Vec2f screen = Window.GetBox().GetSize();
        Send(Thane::MouseMovedEvent({ place.X / screen.X * s_WindowInPoints.X, (1.0f - place.Y / screen.Y) * s_WindowInPoints.Y }));
    }

    void MoveMouse(const Thane::Widget& widget) { MoveMouse((widget.GetBox().Min + widget.GetBox().Max) * 0.5f); }
    void MoveMouseAway() { MoveMouse(Window.GetBox().Max * 0.75f); }

    static void PressMouse() { Send(Thane::MouseButtonPressedEvent(Thane::MouseCode::ButtonLeft)); }
    static void ReleaseMouse() { Send(Thane::MouseButtonReleasedEvent(Thane::MouseCode::ButtonLeft)); }

    std::string GetFocused() {
        const Thane::Widget* focused = Window.GetFocus().Get();
        return focused ? focused->GetName() : "";
    }

    bool IsHighlighted(const Thane::Widget& widget) { return Window.GetFocus().IsHighlighted(widget); }
    bool IsPressedByKey(const Thane::Widget& widget) { return PlayedMenu::IsPressedByKey(Window, widget); }

    Ref<MenuPage> Page = PushAfterGamepad();
    Ref<Thane::Screen> Opened = AddWindow(*Page);
    Thane::Screen& Window = *Opened;

private:
    static Ref<Thane::Screen> AddWindow(MenuPage& page) {
        page.AddScreen();
        return page.GetScreens().GetFromBack().front();
    }
};

struct PlayedButtons : PlayedPage {
    PlayedButtons() { RunFrame(2); }

    Thane::Button& Low = AddButton("Low", 0.0f, 0.0f);
    Thane::Button& Middle = AddButton("Middle", 0.0f, 100.0f);
    Thane::Button& High = AddButton("High", 0.0f, 250.0f);
};
