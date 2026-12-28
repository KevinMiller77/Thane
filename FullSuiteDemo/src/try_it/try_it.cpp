#include <try_it/try_it.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <sounds.h>
#include <try_it/all_pages.h>
#include <try_it/station_page.h>
#include <try_it/try_scenes.h>

using namespace Thane;

namespace Demo {
    static constexpr float StickIsPushed = 0.5f;
    static constexpr char NoteFile[] = "WhatWentWrong.txt";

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
        if (s_TryIt->m_HasDemoBehind)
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
        if (std::getenv("THANE_DEBUG_BACKGROUND"))
            SetSilent(true);
        if (!m_HasDemoBehind)
            RegisterTryRooms();

        m_LogSink = Log::AddSink([this](LogLevel, const char* text) {
            const std::string line = text;
            m_Recording.Log.Add(line.substr(0, line.find_last_not_of('\n') + 1));
        }, false);

        m_Results.Load();
        m_Marks = Actions::Listen({ Str::MarkAllWork, Str::MarkWorks, Str::MarkBroken, Str::MarkSkip, Str::MarkBack }, ActionMoment::Triggered, [this](const ActionEvent& action) { OnMark(action.Name); });
        m_Actions = Events::Listen<ActionEvent>([this](const ActionEvent& action) {
            if (action.Moment == ActionMoment::Triggered)
                m_Recording.GameSaw.Add("Action " + action.Name);
        });

        m_Pages = CreateRef<AllPages>();
        AppStates::Push(m_Pages);
    }

    void TryIt::OnUpdate(float ts) {
        m_Report.OnUpdate();
        if (!m_NoteToOpen || m_Report.WaitsForPicture())
            return;

        // Only now, or the note would be on the picture
        const Ref<BrokenNote> note = CreateRef<BrokenNote>(*m_NoteToOpen);
        m_NoteToOpen.reset();
        m_Note = note;
        AppStates::Push(note);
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
        if (const Ref<BrokenNote> note = m_Note.lock())
            note->Type(event);
        else
            NoteDevice(event);
    }

    void TryIt::NoteGamepads(Event& event) {
        if (event.GetEventType() == EventType::GamepadFound) {
            const auto& found = static_cast<const GamepadFoundEvent&>(event);
            m_Gamepads[found.GetGamepad()] = found.GetKind();
        } else if (event.GetEventType() == EventType::GamepadLost) {
            m_Gamepads.erase(static_cast<const GamepadLostEvent&>(event).GetGamepad());
        }
    }

    // Not the keys and buttons of the marks
    void TryIt::NoteDevice(Event& event) {
        if (event.GetEventType() == EventType::KeyPressed) {
            const KeyCode key = (KeyCode)static_cast<KeyPressedEvent&>(event).GetKeyCode();
            static const std::set<KeyCode> s_Ways = { KeyCode::Up, KeyCode::Down, KeyCode::Left, KeyCode::Right, KeyCode::W, KeyCode::A, KeyCode::S, KeyCode::D };
            if (s_Ways.contains(key))
                UseDevice(TryDevice::Keys);
        } else if (event.GetEventType() == EventType::MouseMoved || event.GetEventType() == EventType::MouseButtonPressed || event.GetEventType() == EventType::MouseScrolled) {
            UseDevice(TryDevice::Mouse);
        } else if (event.GetEventType() == EventType::GamepadInput) {
            const auto& input = static_cast<const GamepadInputEvent&>(event);
            if (input.GetInput() == GamepadCode::DPad && input.GetValue() != Vec2f())
                UseDevice(TryDevice::DPad);
            const bool isStick = input.GetInput() == GamepadCode::LeftStick || input.GetInput() == GamepadCode::RightStick;
            if (isStick && Vec2f::Magnitude(input.GetValue()) > StickIsPushed)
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

        if (mark == Str::MarkAllWork)
            MarkAllWork(*m_Station);
        else if (mark == Str::MarkWorks)
            MarkStation(*m_Station, Mark::Works);
        else if (mark == Str::MarkBroken)
            MarkStation(*m_Station, Mark::Broken);
        else if (mark == Str::MarkSkip)
            ShowNextStation();
        else
            CloseAbovePages();
    }

    void TryIt::MarkAllWork(const Station& station) {
        for (TryDevice device : station.Devices) {
            if (CanBeTried(device))
                m_Results.Set(station.Name, device, Mark::Works);
        }

        ShowNextStation();
    }

    void TryIt::MarkStation(const Station& station, Mark mark) {
        const TryDevice device = FindMarkedDevice(station);
        m_Results.Set(station.Name, device, mark);
        m_MarkedNow.insert(device);
        if (mark == Mark::Broken) {
            m_NoteToOpen = m_Report.Write(station.Name, GetDeviceName(device), m_Gamepads, m_Recording) / NoteFile;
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

        m_Pages->PausesBelow = m_Pages->HidesBelow = true;
        m_Station = nullptr;
        m_NoteToOpen.reset();
    }

    void TryIt::ShowStation(const Station& station) {
        s_TryIt->CloseAbovePages();
        s_TryIt->m_Pages->PausesBelow = s_TryIt->m_Pages->HidesBelow = station.Below != StationBelow::Scene;
        s_TryIt->m_Station = &station;
        s_TryIt->m_Used.reset();
        s_TryIt->m_MarkedNow.clear();

        Saw("Station " + station.Name);
        if (station.Below == StationBelow::GameKeys)
            AppStates::Push(CreateRef<GameBelow>());
        AppStates::Push(CreateRef<StationPage>(station));
    }

    // A station with a scene would throw away the one of the demo
    bool TryIt::CanOpen(const Station& station) {
        return station.Below != StationBelow::Scene || !s_TryIt->m_HasDemoBehind;
    }

    std::vector<const Station*> TryIt::ListOpenStations() {
        std::vector<const Station*> all = ListStations();
        std::erase_if(all, [](const Station* station) { return !CanOpen(*station); });

        return all;
    }

    std::string TryIt::DescribeGamepads() {
        std::string gamepads;
        for (const auto& [number, kind] : s_TryIt->m_Gamepads)
            gamepads += (gamepads.empty() ? "" : ", ") + std::to_string(number) + " " + GamepadKindNames.at(kind);

        return "Plugged in: " + (gamepads.empty() ? "no gamepad" : gamepads);
    }

    void TryIt::ShowNextStation() {
        const std::vector<const Station*> all = ListOpenStations();
        const auto here = std::ranges::find(all, m_Station);
        if (here == all.end() || here + 1 == all.end())
            CloseAbovePages();
        else
            ShowStation(**(here + 1));
    }

    // The first one again when all have a mark
    const Station& TryIt::FindNextUntried() {
        const std::vector<const Station*> all = ListOpenStations();
        const auto next = std::ranges::find_if(all, [](const Station* station) {
            return std::ranges::any_of(station->Devices, [&](TryDevice device) { return s_TryIt->CanBeTried(device) && !s_TryIt->m_Results.Has(station->Name, device); });
        });

        return next != all.end() ? **next : *all.front();
    }

    void TryIt::GoThroughAll() {
        ShowStation(FindNextUntried());
    }
}
