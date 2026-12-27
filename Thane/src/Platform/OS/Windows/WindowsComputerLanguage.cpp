#include <Core/PlatformInfo.h>
#include <Text/ComputerLanguage.h>

#ifdef THN_PLATFORM_WINDOWS

#include <filesystem>
#include <vector>

#include <Windows.h>

namespace Thane {
    // Windows gives a list, each language with a zero behind it, so the first one ends at the first zero
    std::string GetComputerLanguage() {
        ULONG count = 0, size = 0;
        if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size) || size == 0)
            return "";

        std::vector<wchar_t> languages(size);
        if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, languages.data(), &size) || count == 0)
            return "";

        return std::filesystem::path(languages.data()).u8string();
    }
}

#endif
