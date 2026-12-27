#include <try_it/try_it.h>

#include <algorithm>
#include <cmath>

#include <try_it/all_pages.h>
#include <try_it/station_page.h>

using namespace Thane;

namespace Demo {
    static constexpr float StickIsPushed = 0.5f;

    static const std::map<GamepadCode, std::string> MarksByButton = {
        { GamepadCode::South, Str::MarkWorks }, { GamepadCode::East, Str::MarkBroken }, { GamepadCode::North, Str::MarkSkip }, { GamepadCode::West, Str::MarkBack }
    };

    static Ref<TryIt> s_TryIt;

    void TryIt::Open() {
        if (s_TryIt)
            return;

        s_TryIt = CreateRef<TryIt>();
        Application::Get()->PushOverlay(s_TryIt);
    }

    // Without the demo behind it there is nothing to go back to
    void TryIt::Close() {
        s_TryIt->CloseAbovePages();
        if (Scenes::GetCurrent())
            AppStates::Pop(s_TryIt->m_Pages);
        else
            Application::Get()->RequestExit();
    }

    // Only once the pages are gone, because they ask it for words until then
    void TryIt::End() {
        if (s_TryIt)
            Application::Get()->PopOverlay(s_TryIt);
    }

    void TryIt::OnAttach() {
        m_LogSink = Log::AddSink([this](LogLevel, const char* text) {
            const std::string line = text;
            m_Recording.Log.Add(line.substr(0, line.find_last_not_of('\n') + 1));
        }, false);

        m_Results.Load();
        m_Marks = Actions::Listen({ Str::MarkWorks, Str::MarkBroken, Str::MarkSkip, Str::MarkBack }, ActionMoment::Triggered, [this](const ActionEvent& action) { OnMark(action.Name); });
        m_Actions = Events::Listen<ActionEvent>([this](const ActionEvent& action) {
            if (action.Moment == ActionMoment::Triggered)
                m_Recording.GameSaw.Add("Action " + action.Name);
        });

        m_Pages = CreateRef<AllPages>();
        AppStates::Push(m_Pages);
    }

    void TryIt::OnUpdate(float ts) {
        m_Report.OnUpdate();
    }

    void TryIt::OnDetach() {
        m_Report.Finish();
        Log::RemoveSink(m_LogSink);
        m_Pages = nullptr;
        s_TryIt = nullptr;
    }

    void TryIt::Saw(const std::string& what) {
        LOG_INF("[TryIt] %s\n", what.c_str());
        if (s_TryIt)
            s_TryIt->m_Recording.GameSaw.Add(what);
    }

    std::string TryIt::DescribeDevice() {
        const bool isGamepad = Actions::GetDevice() == InputDevice::Gamepad;
        return "Device: " + (isGamepad ? "gamepad, " + GamepadKindNames.at(Actions::GetGamepadKind()) : std::string("keyboard and mouse"));
    }

    std::string TryIt::DescribeInputNow() {
        return s_TryIt ? "Came in: " + s_TryIt->m_Recording.CameIn.GetLast() : "";
    }

    std::string TryIt::DescribeSeen() {
        return s_TryIt ? "Game saw: " + s_TryIt->m_Recording.GameSaw.GetLast() : "";
    }

    std::string TryIt::DescribeSpeed() {
        return std::to_string((int)std::lround(Application::Get()->GetFPS())) + " frames a second";
    }

    void TryIt::OnPlatformEvent(Event& event) {
        const std::string input = DescribeInput(event);
        if (!input.empty())
            m_Recording.CameIn.Add(input);

        NoteGamepads(event);
        if (event.GetEventType() == EventType::GamepadInput && MarkByGamepad(static_cast<GamepadInputEvent&>(event)))
            event.Handle();
        else
            NoteDevice(event);
    }

    void TryIt::NoteGamepads(Event& event) {
        if (event.GetEventType() == EventType::GamepadFound) {
            const auto& found = static_cast<const GamepadFoundEvent&>(event);
            m_Gamepads[found.GetGamepad()] = found.GetKind();
        } else if (event.GetEventType() == EventType::GamepadLost) {
            const int lost = static_cast<const GamepadLostEvent&>(event).GetGamepad();
            m_Gamepads.erase(lost);
            m_HeldTriggers.erase(lost);
            std::erase_if(m_HeldMarks, [&](const auto& held) { return held.first == lost; });
        }
    }

    // An action can't ask for two buttons at once, so this looks at the buttons themselves. True if the press is a mark, which nobody else should hear
    bool TryIt::MarkByGamepad(const GamepadInputEvent& event) {
        const bool wasHeld = m_HeldTriggers.contains(event.GetGamepad());
        if (event.GetInput() == GamepadCode::LeftTrigger) {
            if (InputSettings::GetCurrent().GetPressPoint(GamepadCode::LeftTrigger).IsPressed(event.GetValue().X, wasHeld))
                m_HeldTriggers.insert(event.GetGamepad());
            else
                m_HeldTriggers.erase(event.GetGamepad());

            return false;
        }

        const auto mark = MarksByButton.find(event.GetInput());
        const std::pair<int, GamepadCode> button = { event.GetGamepad(), event.GetInput() };
        if (event.GetValue().X <= 0.0f)
            m_HeldMarks.erase(button);
        if (!wasHeld || event.GetValue().X <= 0.0f || mark == MarksByButton.end())
            return false;

        if (m_HeldMarks.insert(button).second)
            OnMark(mark->second);

        return true;
    }

    // Not the keys and buttons of the marks
    void TryIt::NoteDevice(Event& event) {
        if (event.GetEventType() == EventType::KeyPressed) {
            const KeyCode key = (KeyCode)static_cast<KeyPressedEvent&>(event).GetKeyCode();
            if (key == KeyCode::Up || key == KeyCode::Down || key == KeyCode::Left || key == KeyCode::Right)
                UseDevice(TryDevice::Keys);
        } else if (event.GetEventType() == EventType::MouseMoved || event.GetEventType() == EventType::MouseButtonPressed || event.GetEventType() == EventType::MouseScrolled) {
            UseDevice(TryDevice::Mouse);
        } else if (event.GetEventType() == EventType::GamepadInput) {
            const auto& input = static_cast<const GamepadInputEvent&>(event);
            if (input.GetInput() == GamepadCode::DPad && input.GetValue() != Vec2f())
                UseDevice(TryDevice::DPad);
            if (input.GetInput() == GamepadCode::LeftStick && Vec2f::Magnitude(input.GetValue()) > StickIsPushed)
                UseDevice(TryDevice::Stick);
        }
    }

    void TryIt::UseDevice(TryDevice device) {
        if (m_Station && std::ranges::count(m_Station->Devices, device) > 0)
            m_Used = device;
    }

    bool TryIt::CanBeTried(TryDevice device) const {
        return !m_Gamepads.empty() || (device != TryDevice::DPad && device != TryDevice::Stick);
    }

    // The one that was used since the last mark, or else the first that has none yet on this visit
    TryDevice TryIt::FindMarkedDevice(const Station& station) const {
        if (m_Used)
            return *m_Used;

        const auto next = std::ranges::find_if(station.Devices, [&](TryDevice device) { return CanBeTried(device) && !m_MarkedNow.contains(device); });
        return next != station.Devices.end() ? *next : station.Devices.front();
    }

    std::string TryIt::DescribeMarks(const Station& station) {
        std::string marks;
        for (TryDevice device : station.Devices)
            marks += (marks.empty() ? "" : "     ") + s_TryIt->m_Results.Describe(station.Name, device);

        return marks;
    }

    std::string TryIt::DescribeMarkedDevice(const Station& station) {
        return DescribeMarks(station) + "          The next mark is for: " + GetDeviceName(s_TryIt->FindMarkedDevice(station));
    }

    void TryIt::OnMark(const std::string& mark) {
        Saw(mark);
        if (!m_Station)
            return;

        if (mark == Str::MarkWorks)
            MarkStation(*m_Station, Mark::Works);
        else if (mark == Str::MarkBroken)
            MarkStation(*m_Station, Mark::Broken);
        else if (mark == Str::MarkSkip)
            ShowNextStation();
        else
            CloseAbovePages();
    }

    void TryIt::MarkStation(const Station& station, Mark mark) {
        const TryDevice device = FindMarkedDevice(station);
        m_Results.Set(station.Name, device, mark);
        m_MarkedNow.insert(device);
        if (mark == Mark::Broken) {
            m_Report.Write(station.Name, GetDeviceName(device), m_Gamepads, m_Recording);
            return;
        }

        m_Used.reset();
        const bool isDone = std::ranges::all_of(station.Devices, [&](TryDevice other) { return !CanBeTried(other) || m_MarkedNow.contains(other); });
        if (isDone)
            ShowNextStation();
    }

    // Also what a station has opened on top of itself
    void TryIt::CloseAbovePages() {
        const std::vector<Ref<AppState>>& states = AppStates::GetFromBottom();
        for (auto state = states.rbegin(); state != states.rend() && *state != m_Pages; ++state)
            AppStates::Pop(*state);

        m_Station = nullptr;
    }

    void TryIt::ShowStation(const Station& station) {
        s_TryIt->CloseAbovePages();
        s_TryIt->m_Station = &station;
        s_TryIt->m_Used.reset();
        s_TryIt->m_MarkedNow.clear();

        Saw("Station " + station.Name);
        AppStates::Push(CreateRef<StationPage>(station));
    }

    void TryIt::ShowNextStation() {
        const std::vector<const Station*> all = ListBuiltStations();
        const auto here = std::ranges::find(all, m_Station);
        if (here == all.end() || here + 1 == all.end())
            CloseAbovePages();
        else
            ShowStation(**(here + 1));
    }

    // The first one again when all have a mark
    const Station& TryIt::FindNextUntried() {
        const std::vector<const Station*> all = ListBuiltStations();
        const auto next = std::ranges::find_if(all, [](const Station* station) {
            return std::ranges::any_of(station->Devices, [&](TryDevice device) { return s_TryIt->CanBeTried(device) && !s_TryIt->m_Results.Has(station->Name, device); });
        });

        return next != all.end() ? **next : *all.front();
    }

    void TryIt::GoThroughAll() {
        ShowStation(FindNextUntried());
    }
}
