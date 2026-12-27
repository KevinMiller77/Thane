#include <try_it/broken_report.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>

#include <Debugging/DebugVariables.h>
#include <Debugging/FrameCapture.h>
#include <Utils/FileIO.h>
#include <try_it/results.h>

using namespace Thane;

namespace Demo {
    Str( Page                 );
    Str( TriedWith            );
    Str( Time                 );
    Str( System               );
    Str( Window               );
    Str( RealPixelsPerPoint   );
    Str( IsFullscreen         );
    Str( IsMaximized          );
    Str( DeviceInUse          );
    Str( Gamepads             );
    Str( FramesPerSecond      );

    static constexpr char FactsFile[]     = "Facts.yaml";
    static constexpr char CameInFile[]    = "CameIn.txt";
    static constexpr char GameSawFile[]   = "GameSaw.txt";
    static constexpr char LogFile[]       = "Log.txt";
    static constexpr char PictureFile[]   = "Window.png";

    static constexpr char PictureFolder[] = "FullSuiteDemoPictures";
    static constexpr char PictureEnding[] = ".png";
    static constexpr char FolderTime[]    = "%Y-%m-%d %H-%M-%S";

    static constexpr int MostWaits = 100;
    static constexpr std::chrono::milliseconds Wait(20);

    static void SetVariable(const char* name, const std::string& value) {
#if defined(_WIN32)
        _putenv_s(name, value.c_str());
#else
        setenv(name, value.c_str(), 1);
#endif
    }

    // Before the window is made. A run that takes pictures of its own keeps its folder
    void BrokenReport::AllowPictures() {
        if (std::getenv(DebugVariables::CaptureEnabled))
            return;

        std::error_code error;
        const std::filesystem::path folder = std::filesystem::temp_directory_path(error) / PictureFolder;
        std::filesystem::remove_all(folder, error);

        SetVariable(DebugVariables::CaptureEnabled, "1");
        SetVariable(DebugVariables::CaptureFPS, "0");
        SetVariable(DebugVariables::CaptureDir, folder.string());
    }

    static std::filesystem::path FindNewestPicture() {
        const char* folder = std::getenv(DebugVariables::CaptureDir);
        if (!folder)
            return {};

        std::filesystem::path newest;
        std::filesystem::file_time_type newestTime = std::filesystem::file_time_type::min();
        for (const std::filesystem::path& file : ListVisibleFiles(folder)) {
            std::error_code error;
            const std::filesystem::file_time_type time = std::filesystem::last_write_time(file, error);
            if (file.extension() == PictureEnding && !error && time > newestTime) {
                newest = file;
                newestTime = time;
            }
        }

        return newest;
    }

    static YAML::Node CollectFacts(const std::string& station, const std::string& device, const std::map<int, GamepadKind>& gamepads) {
        Application* app = Application::Get();
        const Ref<Thane::Window> window = app->GetWindow();

        YAML::Node facts;
        facts[Str::Page] = station;
        facts[Str::TriedWith] = device;
        facts[Str::Time] = DescribeTime(std::chrono::system_clock::now(), FolderTime);
        facts[Str::System] = GetSystemName();

        facts[Str::Window] = std::to_string(window->GetWidth()) + " x " + std::to_string(window->GetHeight());
        facts[Str::RealPixelsPerPoint] = window->GetRealPixelsPerPoint();
        facts[Str::IsFullscreen] = !window->IsWindowed();
        facts[Str::IsMaximized] = window->IsMaximized();
        facts[Str::FramesPerSecond] = app->GetFPS();

        facts[Str::DeviceInUse] = Actions::GetDevice() == InputDevice::Gamepad ? "Gamepad" : "KeyboardAndMouse";
        facts[Str::Gamepads] = YAML::Node(YAML::NodeType::Sequence);
        for (const auto& [number, kind] : gamepads)
            facts[Str::Gamepads].push_back(std::to_string(number) + " " + GamepadKindNames.at(kind));

        return facts;
    }

    static std::filesystem::path MakeFolder(const std::string& station) {
        const std::string name = DescribeTime(std::chrono::system_clock::now(), FolderTime) + " " + station;
        std::filesystem::path folder = Results::GetFolder() / name;
        for (int number = 1; std::filesystem::exists(folder); number++)
            folder = Results::GetFolder() / (name + " " + std::to_string(number));

        std::error_code error;
        std::filesystem::create_directories(folder, error);
        if (error)
            LOG_ERR("[TryIt] %s can't be made: %s\n", folder.string().c_str(), error.message().c_str());

        return folder;
    }

    std::filesystem::path BrokenReport::Write(const std::string& station, const std::string& device, const std::map<int, GamepadKind>& gamepads, const Recording& recording) {
        Finish();

        const std::filesystem::path folder = MakeFolder(station);
        LOG_INF("[TryIt] Broken is written to %s\n", folder.string().c_str());
        SaveFile(folder / FactsFile, YAML::Dump(CollectFacts(station, device, gamepads)));
        SaveFile(folder / CameInFile, recording.CameIn.Write());
        SaveFile(folder / GameSawFile, recording.GameSaw.Write());
        SaveFile(folder / LogFile, recording.Log.Write());

        if (!FrameCapture::IsEnabled())
            return folder;

        m_Wanted = WantedPicture { folder / PictureFile, FindNewestPicture() };
        FrameCapture::RequestCapture();

        return folder;
    }

    // The engine writes the picture on another thread and doesn't say when it is there, so it is taken once it has stopped growing
    void BrokenReport::OnUpdate() {
        if (!m_Wanted)
            return;

        const std::filesystem::path picture = FindNewestPicture();
        std::error_code error;
        const uintmax_t size = picture.empty() || picture == m_Wanted->Newest ? 0 : std::filesystem::file_size(picture, error);
        if (error || size == 0 || size != std::exchange(m_Wanted->Size, size))
            return;

        std::filesystem::copy_file(picture, m_Wanted->Target, error);
        if (error)
            LOG_ERR("[TryIt] The picture can't be copied: %s\n", error.message().c_str());
        if (picture.parent_path().filename() == PictureFolder)
            std::filesystem::remove(picture, error);

        m_Wanted.reset();
    }

    void BrokenReport::Finish() {
        for (int waits = 0; m_Wanted && waits < MostWaits; waits++) {
            std::this_thread::sleep_for(Wait);
            OnUpdate();
        }

        m_Wanted.reset();
    }
}
