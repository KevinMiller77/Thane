#include <Core/PlatformInfo.h>
#include <Text/ComputerLanguage.h>

#ifdef THN_PLATFORM_LINUX

#include <cstdlib>
#include <sstream>

namespace Thane {
    static constexpr char s_AllVariable[]       = "LC_ALL";
    static constexpr char s_MessagesVariable[]  = "LC_MESSAGES";
    static constexpr char s_LanguageVariable[]  = "LANG";
    static constexpr char s_LanguagesVariable[] = "LANGUAGE";

    static constexpr char s_CLocale[]     = "C";
    static constexpr char s_PosixLocale[] = "POSIX";

    static constexpr char s_BetweenLanguages = ':';

    static std::string GetVariable(const char* name) {
        const char* value = std::getenv(name);
        return value ? value : "";
    }

    static std::string FindLocale() {
        for (const char* variable : { s_AllVariable, s_MessagesVariable, s_LanguageVariable }) {
            if (const std::string locale = GetVariable(variable); !locale.empty())
                return locale;
        }

        return "";
    }

    // LANGUAGE is a list, and it comes before the locale. The locale C has no language, and there the list doesn't count, as in other programs
    std::vector<std::string> GetComputerLanguages() {
        const std::string ofLocale = ConvertLocaleToCode(FindLocale());
        if (ofLocale.empty() || ofLocale == s_CLocale || ofLocale == s_PosixLocale)
            return {};

        std::vector<std::string> languages;
        std::istringstream list(GetVariable(s_LanguagesVariable));
        for (std::string locale; std::getline(list, locale, s_BetweenLanguages);) {
            if (!locale.empty())
                languages.push_back(ConvertLocaleToCode(locale));
        }
        languages.push_back(ofLocale);

        return languages;
    }
}

#endif
