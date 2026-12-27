#include <Core/PlatformInfo.h>
#include <Text/ComputerLanguage.h>

#ifdef THN_PLATFORM_WINDOWS

#include <cwchar>
#include <filesystem>
#include <vector>

#include <Windows.h>

namespace Thane {
    // Windows gives one text, with a zero behind each language and one more at the end
    std::vector<std::string> GetComputerLanguages() {
        ULONG count = 0, size = 0;
        if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size) || size == 0)
            return {};

        std::vector<wchar_t> text(size);
        if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, text.data(), &size))
            return {};

        std::vector<std::string> languages;
        for (const wchar_t* language = text.data(); *language; language += std::wcslen(language) + 1)
            languages.push_back(std::filesystem::path(language).u8string());

        return languages;
    }
}

#endif
