#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include <Thane.h>
#include <try_it/recording.h>

namespace Demo {
    class BrokenReport {
    public:
        static void AllowPictures();

        std::filesystem::path Write(const std::string& station, const std::string& device, const std::map<int, Thane::GamepadKind>& gamepads, const Recording& recording);
        void OnUpdate();
        void Finish();
        bool WaitsForPicture() const { return m_Wanted.has_value(); }

    private:
        struct WantedPicture {
            std::filesystem::path Target;
            std::filesystem::path Newest;
            uintmax_t Size = 0;
        };

        std::optional<WantedPicture> m_Wanted;
    };
}
