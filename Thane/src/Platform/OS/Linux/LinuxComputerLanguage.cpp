#include <Core/PlatformInfo.h>
#include <Text/ComputerLanguage.h>

#ifdef THN_PLATFORM_LINUX

#include <cstdlib>

namespace Thane {
    static constexpr char s_AllVariable[]      = "LC_ALL";
    static constexpr char s_MessagesVariable[] = "LC_MESSAGES";
    static constexpr char s_LanguageVariable[] = "LANG";

    std::string GetComputerLanguage() {
        for (const char* variable : { s_AllVariable, s_MessagesVariable, s_LanguageVariable }) {
            const char* locale = std::getenv(variable);
            if (locale && *locale)
                return ConvertLocaleToCode(locale);
        }

        return "";
    }
}

#endif
