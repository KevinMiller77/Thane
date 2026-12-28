#pragma once

#include <functional>

#include <try_it/station.h>
#include <try_it/try_state.h>

namespace Demo {
    class GameBelow : public Thane::AppState, public Thane::EventListener<Thane::ActionEvent> {
    public:
        GameBelow();

    protected:
        void OnEvent(const Thane::ActionEvent& action) override;
    };

    class StationPage : public TryState {
    public:
        std::function<void()> OnLeave;
        // In points from the left upper corner of the window
        std::function<void(const Thane::Vec2f& place)> OnMouseMoved;

        explicit StationPage(const Station& station);

        using AppState::AddScreen;
        using Layer::After;
        using Layer::Animate;
        using Layer::AnimateValue;
        using Layer::Every;
        using Layer::StartDialogue;

        Thane::Screen& GetScreen() { return *m_Screen; }

        void OnDetach() override;
        void OnPlatformEvent(Thane::Event& event) override;

    protected:
        void BuildScreens() override;

    private:
        const Station& m_Station;
        Thane::Screen* m_Screen = nullptr;
    };
}
