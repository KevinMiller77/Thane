#pragma once

#include <try_it/station.h>
#include <try_it/try_state.h>

namespace Demo {
    class StationPage : public TryState, public Thane::EventListener<Thane::ActionEvent> {
    public:
        explicit StationPage(const Station& station);

        using AppState::AddScreen;
        using Layer::After;
        using Layer::Every;

        Thane::Screen& GetScreen() { return *m_Screen; }

    protected:
        void BuildScreens() override;
        void OnEvent(const Thane::ActionEvent& action) override;

    private:
        const Station& m_Station;
        Thane::Screen* m_Screen = nullptr;
    };
}
