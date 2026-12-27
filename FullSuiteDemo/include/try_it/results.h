#pragma once

#include <filesystem>
#include <map>
#include <string>

#include <Thane.h>

namespace Demo {
    enum class TryDevice { Keys, DPad, Stick, Mouse };
    enum class Mark { Works, Broken };

    struct SavedResults {
        std::map<std::string, std::map<std::string, std::map<std::string, Mark>>> Systems;
    };

    class Results {
    public:
        void Load();
        void Set(const std::string& station, TryDevice device, Mark mark);
        bool Has(const std::string& station, TryDevice device) const;
        std::string Describe(const std::string& station, TryDevice device) const;

        static std::filesystem::path GetFolder();

    private:
        SavedResults m_Saved;
    };

    std::string GetSystemName();
    std::string GetDeviceName(TryDevice device);
}
