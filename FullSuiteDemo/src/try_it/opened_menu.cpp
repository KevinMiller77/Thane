#include <try_it/opened_menu.h>

#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static const Vec4f MenuColor = { 0.13f, 0.17f, 0.26f, 1.0f };
    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };

    OpenedMenu::OpenedMenu(const std::string& name, const Fill& fill) : TryState(name), m_Fill(fill) {
        PausesBelow = true;
    }

    void OpenedMenu::Open(const std::string& name, const Fill& fill) {
        AppStates::Push(CreateRef<OpenedMenu>(name, fill));
    }

    void OpenedMenu::BuildScreens() {
        TryIt::Saw(GetName() + " opened");
        m_Screen = &AddScreen(GetName());

        Column& menu = m_Screen->Add<Column>();
        menu.Place = Place::Center;
        menu.Padding = Vec2f(48.0f, 36.0f);
        menu.Gap = 16.0f;
        menu.Back.Color = MenuColor;

        AddWords(menu, GetName(), 36.0f, Yellow);
        m_Fill(*this, menu);
    }

    void OpenedMenu::OnDetach() {
        TryIt::Saw(GetName() + " closed");
    }

    void OpenedMenu::CloseOnBack() {
        m_Screen->OnBack = [this] {
            TryIt::Saw("Back in " + GetName());
            Close();
        };
    }
}
