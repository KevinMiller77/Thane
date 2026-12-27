#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <Thane.h>
#include <try_it/broken_report.h>
#include <try_it/recording.h>
#include <try_it/results.h>
#include <try_it/station.h>

namespace Demo {
    Str( MarkWorks  );
    Str( MarkBroken );
    Str( MarkSkip   );
    Str( MarkBack   );

    class TryIt : public Thane::Layer {
    public:
        TryIt() : Layer("TryIt") {}

        static void Open();
        static void Close();
        static void End();

        static void Saw(const std::string& what);
        static std::string DescribeDevice();
        static std::string DescribeInputNow();
        static std::string DescribeSeen();
        static std::string DescribeSpeed();

        static void ShowStation(const Station& station);
        static void GoThroughAll();
        static const Station& FindNextUntried();
        static std::string DescribeMarks(const Station& station);
        static std::string DescribeMarkedDevice(const Station& station);

        void OnAttach() override;
        void OnUpdate(float ts) override;
        void OnDetach() override;
        void OnPlatformEvent(Thane::Event& event) override;

    private:
        void NoteGamepads(Thane::Event& event);
        void NoteDevice(Thane::Event& event);
        void UseDevice(TryDevice device);
        bool MarkByGamepad(const Thane::GamepadInputEvent& event);

        void OnMark(const std::string& mark);
        void MarkStation(const Station& station, Mark mark);
        void ShowNextStation();
        void CloseAbovePages();

        bool CanBeTried(TryDevice device) const;
        TryDevice FindMarkedDevice(const Station& station) const;

        Recording m_Recording;
        Results m_Results;
        BrokenReport m_Report;
        uint32_t m_LogSink = 0;

        const Station* m_Station = nullptr;
        std::optional<TryDevice> m_Used;
        std::set<TryDevice> m_MarkedNow;

        std::map<int, Thane::GamepadKind> m_Gamepads;
        std::set<int> m_HeldTriggers;
        std::set<std::pair<int, Thane::GamepadCode>> m_HeldMarks;

        Ref<Thane::AppState> m_Pages;
        Thane::Listener m_Marks;
        Thane::Listener m_Actions;
    };
}
