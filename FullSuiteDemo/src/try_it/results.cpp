#include <try_it/results.h>

#include <Storage/FieldsYAML.h>
#include <Utils/FileIO.h>
#include <save_files.h>

using namespace Thane;

namespace Demo {
    static constexpr char Folder[] = "TryIt";
    static constexpr char File[]   = "Results.yaml";

    static const std::map<TryDevice, std::string> DeviceNames = {
        { TryDevice::Keys, "Arrow keys" }, { TryDevice::DPad, "D-pad" }, { TryDevice::Stick, "Stick" }, { TryDevice::Mouse, "Mouse" }
    };

    std::string GetDeviceName(TryDevice device) {
        return DeviceNames.at(device);
    }

    std::string GetSystemName() {
#if defined(THN_PLATFORM_MACOS)
        return "Mac";
#elif defined(THN_PLATFORM_WINDOWS)
        return "Windows";
#else
        return "Linux";
#endif
    }

    std::filesystem::path Results::GetFolder() {
        return GetSaveFile(Str::Demo).parent_path() / Folder;
    }

    void Results::Load() {
        std::string text;
        if (!std::filesystem::exists(GetFolder() / File) || !LoadFile(GetFolder() / File, text))
            return;

        try {
            LoadValue(YAML::Load(text), m_Saved);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[TryIt] %s can't be read: %s\n", File, error.what());
        }
    }

    void Results::Set(const std::string& station, TryDevice device, Mark mark) {
        m_Saved.Systems[GetSystemName()][station][GetDeviceName(device)] = mark;

        std::error_code error;
        std::filesystem::create_directories(GetFolder(), error);
        if (!SaveFile(GetFolder() / File, YAML::Dump(SaveValue(m_Saved))))
            LOG_ERR("[TryIt] %s can't be written\n", File);
    }

    static const Mark* FindMark(const SavedResults& saved, const std::string& station, TryDevice device) {
        const auto system = saved.Systems.find(GetSystemName());
        if (system == saved.Systems.end())
            return nullptr;

        const auto marks = system->second.find(station);
        if (marks == system->second.end())
            return nullptr;

        const auto mark = marks->second.find(GetDeviceName(device));
        return mark != marks->second.end() ? &mark->second : nullptr;
    }

    bool Results::Has(const std::string& station, TryDevice device) const {
        return FindMark(m_Saved, station, device) != nullptr;
    }

    // With the tags of rich text
    std::string Results::Describe(const std::string& station, TryDevice device) const {
        const Mark* mark = FindMark(m_Saved, station, device);
        const std::string words = !mark ? "[color=#A0A0A0]not tried[/color]" : *mark == Mark::Works ? "[color=#8CF28C]works[/color]" : "[color=#FF6666]broken[/color]";

        return GetDeviceName(device) + " " + words;
    }
}
