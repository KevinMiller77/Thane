#pragma once

#include <string>
#include <utility>

#include <Thane.h>
#include <Core/ScreenKeys.h>
#include <UI/Highlight.h>

#include "clicked_page.h"

struct FocusedPage : ClickedPage {
    FocusedPage() {
        Thane::Highlight::Use(Thane::HighlightedBy::Keys);
        Thane::ScreenKeys::SetScreen(&Window);
    }

    ~FocusedPage() { Thane::ScreenKeys::Reset(); }

    void UseMouse() { Thane::Highlight::Reset(); }

    void RunFrame() {
        const bool isFirst = !std::exchange(m_HasRun, true);
        for (int i = 0; i < (isFirst ? 2 : 1); i++) {
            ClickedPage::RunFrame();
            Window.GetFocus().Refresh();
            Window.ShowNewFocus();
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

    std::string GetFocused() {
        const Thane::Widget* focused = Window.GetFocus().Get();
        return focused ? focused->GetName() : "";
    }

    bool IsHighlighted(const Thane::Widget& widget) { return Window.GetFocus().IsHighlighted(widget); }

private:
    bool m_HasRun = false;
};

struct ThreeButtons : FocusedPage {
    ThreeButtons() { RunFrame(); }

    Thane::Button& Low = AddButton("Low", 0.0f, 0.0f);
    Thane::Button& Middle = AddButton("Middle", 0.0f, 100.0f);
    Thane::Button& High = AddButton("High", 0.0f, 250.0f);
};
