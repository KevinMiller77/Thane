#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>

#include <Thane.h>
#include <try_it/broken_note.h>
#include <try_it/broken_report.h>
#include <try_it/recording.h>
#include <try_it/results.h>
#include <try_it/station.h>

namespace Demo {
    Str( MarkAllWork );
    Str( MarkWorks   );
    Str( MarkBroken  );
    Str( MarkSkip    );
    Str( MarkBack    );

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
        static std::string DescribeGamepads();

        static bool CanOpen(const Station& station);
        static std::vector<const Station*> ListOpenStations();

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

        void OnMark(const std::string& mark);
        void MarkAllWork(const Station& station);
        void MarkStation(const Station& station, Mark mark);
        void ShowNextStation();
        void CloseAbovePages();

        bool CanBeTried(TryDevice device) const;
        TryDevice FindMarkedDevice(const Station& station) const;

        const bool m_HasDemoBehind = Thane::Scenes::GetCurrent() != nullptr;

        Recording m_Recording;
        Results m_Results;
        BrokenReport m_Report;
        std::optional<std::filesystem::path> m_NoteToOpen;
        std::weak_ptr<BrokenNote> m_Note;
        uint32_t m_LogSink = 0;

        const Station* m_Station = nullptr;
        std::optional<TryDevice> m_Used;
        std::set<TryDevice> m_MarkedNow;

        std::map<int, Thane::GamepadKind> m_Gamepads;

        Ref<Thane::AppState> m_Pages;
        Thane::Listener m_Marks;
        Thane::Listener m_Actions;
    };
}
