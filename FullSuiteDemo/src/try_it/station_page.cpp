#include <try_it/station_page.h>

#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( GameBelowActionSet );
    Str( GameKey            );
    Str( GameMove           );
    Str( GameClick          );
    Str( GameOtherClick     );
    Str( GameWheel          );
    Str( PlayActionSet      );

    static constexpr float SideGap = 48.0f;
    static constexpr float StripRoom = 100.0f;

    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f BehindWords = { 0.0f, 0.0f, 0.0f, 0.75f };
    static const Vec4f Gray = { 0.75f, 0.75f, 0.75f, 1.0f };

    // A state of its own, because the sets of a state itself win over its menus
    GameBelow::GameBelow() : AppState("GameBelow") {
        ActionSets = { AssetManager::Load<ActionSet>(Str::GameBelowActionSet) };
    }

    void GameBelow::OnEvent(const ActionEvent& action) {
        const bool isOfGame = action.Is(Str::GameKey) || action.Is(Str::GameMove) || action.Is(Str::GameClick) || action.Is(Str::GameOtherClick) || action.Is(Str::GameWheel);
        if (isOfGame && action.Moment == ActionMoment::Started)
            TryIt::Saw("The game below heard " + action.Name);
    }

    StationPage::StationPage(const Station& station) : TryState(station.Name), m_Station(station) {
        PausesBelow = HidesBelow = station.Below != StationBelow::Scene;
        if (station.Below == StationBelow::GameKeys)
            Blocks = ActionBlocks::SameInputs;
        if (station.MakeActionSets)
            ActionSets = station.MakeActionSets();
        if (station.Below == StationBelow::Scene)
            ActionSets.push_back(AssetManager::Load<ActionSet>(Str::PlayActionSet));
    }

    void StationPage::BuildScreens() {
        m_Screen = &AddScreen(m_Station.Name);

        Column& page = m_Screen->Add<Column>();
        page.Width = page.Height = Size::Fill();
        page.Padding = Vec2f(SideGap, 28.0f);
        page.Gap = 6.0f;

        Column& words = page.Add<Column>();
        words.Width = Size::Fill();
        words.Gap = 6.0f;
        if (m_Station.Below == StationBelow::Scene)
            words.Back.Color = BehindWords;

        AddWords(words, m_Station.Title, 44.0f, Yellow);
        AddWords(words, m_Station.Do, 28.0f, White).Width = Size::Fill();
        AddWords(words, "What should happen: " + m_Station.Expect, 28.0f, Gray).Width = Size::Fill();
        AddWords(words, [this] { return Text(TryIt::DescribeMarkedDevice(m_Station)); }, 26.0f, White);

        Panel& area = page.Add<Panel>();
        area.Width = area.Height = Size::Fill();
        page.Add<Panel>().Height = StripRoom;

        m_Station.Build(*this, area);
    }

    void StationPage::OnDetach() {
        if (OnLeave)
            OnLeave();
    }

    void StationPage::OnPlatformEvent(Event& event) {
        if (OnInput && event.IsInCategory(EventCategoryInput))
            OnInput(event);
    }
}
