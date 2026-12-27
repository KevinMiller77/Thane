#pragma once

#include <string>

#include <Thane.h>

#include "clicked_page.h"

struct FocusedPage : ClickedPage {
    FocusedPage() {
        Thane::ScreenFocus::UseKeys();
        Window.GetFocus().SetActive(true);
    }

    ~FocusedPage() { Thane::ScreenFocus::UseMouse(); }

    void RunFrame() {
        ClickedPage::RunFrame();
        Window.GetFocus().Refresh();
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

    std::string GetFocused() {
        const Thane::Widget* focused = Window.GetFocus().Get();
        return focused ? focused->GetName() : "";
    }

    bool IsHighlighted(const Thane::Widget& widget) { return Window.GetFocus().IsHighlighted(widget); }
};
