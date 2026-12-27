#pragma once

#include <functional>
#include <string>

#include <try_it/try_state.h>

namespace Demo {
    class OpenedMenu : public TryState {
    public:
        using Fill = std::function<void(OpenedMenu&, Thane::Column&)>;

        OpenedMenu(const std::string& name, const Fill& fill);

        static void Open(const std::string& name, const Fill& fill);
        void CloseOnBack();
        Thane::Screen& GetScreen() { return *m_Screen; }

        using Layer::After;
        using Layer::Every;

        void OnDetach() override;

    protected:
        void BuildScreens() override;

    private:
        Fill m_Fill;
        Thane::Screen* m_Screen = nullptr;
    };
}
