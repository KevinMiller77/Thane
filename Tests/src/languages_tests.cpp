#include <doctest/doctest.h>

#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Text/ComputerLanguage.h>
#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    const std::vector<Language> s_Four = { { "en", "English" }, { "de", "Deutsch" }, { "pt", "Português" }, { "zh-Hant", "繁體中文" } };

    using Codes = std::vector<std::string>;

    struct UsedLanguages {
        explicit UsedLanguages(const std::string& computerLanguage) { REQUIRE(Languages::Use(s_Four, { computerLanguage })); }
        ~UsedLanguages() { Languages::Use({}, {}); }
    };
}

TEST_SUITE("Languages") {
    TEST_CASE("Without languages in the project there is one, en") {
        REQUIRE(Languages::Use({}, { "de" }));
        CHECK(Languages::GetAll() == std::vector<Language> { { "en", "English" } });
        CHECK(Languages::GetCurrent().Code == "en");
    }

    TEST_CASE("It starts with the computer's language, or the closest one, or the main one") {
        const std::pair<const char*, const char*> starts[] = {
            { "de", "de" }, { "de-AT", "de" }, { "pt-BR", "pt" }, { "PT-br", "pt" }, { "zh-Hant-TW", "zh-Hant" },
            { "zh-Hans-CN", "en" }, { "fr-FR", "en" }, { "d", "en" }, { "deu", "en" }, { "", "en" }
        };
        for (const auto& [computer, start] : starts) {
            CAPTURE(computer);
            UsedLanguages used(computer);
            CHECK(Languages::GetCurrent().Code == start);
        }

        Languages::Use({}, {});
    }

    TEST_CASE("Chinese and Norwegian are found in each way that a system writes them") {
        struct Start {
            const char* Computer;
            std::vector<std::string> Project;
            const char* Expected;
        };

        const Start starts[] = {
            { "pt-BR", { "pt", "pt-BR" }, "pt-BR" },
            { "zh-TW", { "zh-Hans", "zh-Hant" }, "zh-Hant" }, { "zh-HK", { "zh-Hans", "zh-Hant" }, "zh-Hant" }, { "zh-MO", { "zh-Hans", "zh-Hant" }, "zh-Hant" },
            { "zh-CN", { "zh-Hant", "zh-Hans" }, "zh-Hans" }, { "zh-SG", { "zh-Hant", "zh-Hans" }, "zh-Hans" },
            { "zh-Hant-TW", { "zh-CN", "zh-TW" }, "zh-TW" }, { "zh-Hans-CN", { "zh-TW", "zh-CN" }, "zh-CN" },
            { "zh-CN", { "zh-Hans", "zh-Hans-CN", "zh-CN" }, "zh-CN" }, { "zh-TW", { "zh", "zh-Hant" }, "zh-Hant" }, { "zh-TW", { "zh-Hans", "zh" }, "zh" },
            { "zh-Hant-HK", { "zh-TW", "zh-HK" }, "zh-HK" }, { "zh-HK", { "zh-CN", "zh-TW" }, "zh-TW" }, { "zh-TW", { "zh-CN" }, "en" },
            { "zh-HK", { "zh-Hans-CN", "zh-Hant-TW" }, "zh-Hant-TW" }, { "zh-Hant", { "zh-Hant-TW" }, "zh-Hant-TW" }, { "zh-SG", { "zh-Hant-TW", "zh-Hans-CN" }, "zh-Hans-CN" },
            { "nb-NO", { "no" }, "no" }, { "nn-NO", { "no" }, "no" }, { "nb-NO", { "no", "nb" }, "nb" }, { "nn", { "nb", "no" }, "no" }, { "no", { "nb" }, "nb" },
            { "no", { "nn", "nb" }, "nb" }, { "no-NO", { "nn" }, "nn" }, { "nb-NO", { "nn" }, "nn" }, { "nn-NO", { "nb" }, "nb" }
        };
        for (const Start& start : starts) {
            CAPTURE(start.Computer);
            CAPTURE(start.Expected);
            std::vector<Language> languages = { { "en", "English" } };
            for (const std::string& code : start.Project)
                languages.push_back({ code, code });

            REQUIRE(Languages::Use(languages, { start.Computer }));
            CHECK(Languages::GetCurrent().Code == start.Expected);
        }
        Languages::Use({}, {});
    }

    TEST_CASE("Another region of the computer's language comes before the main language, but not another way to write it") {
        const std::pair<const char*, std::pair<std::vector<std::string>, const char*>> starts[] = {
            { "en-GB", { { "de", "en-US" }, "en-US" } }, { "en-GB", { { "de", "en-US", "en" }, "en" } }, { "en-GB", { { "de", "en-US", "en-GB" }, "en-GB" } },
            { "en", { { "de", "en-US", "en-AU" }, "en-US" } }, { "es-MX", { { "de", "es-419", "es-ES" }, "es-419" } }, { "es", { { "de", "es-419" }, "es-419" } },
            { "nb-NO", { { "de", "no-NO" }, "no-NO" } }, { "nn-NO", { { "de", "nb-NO" }, "nb-NO" } }, { "no", { { "de", "nn-NO", "nb-NO" }, "nb-NO" } }, { "sr-Latn-RS", { { "de", "sr-Latn-BA" }, "sr-Latn-BA" } }, { "sr-Latn-RS", { { "de", "sr-Cyrl-RS" }, "de" } },
            { "zh-TW", { { "de", "zh-CN" }, "de" } }, { "zh-HK", { { "de", "zh-CN", "zh-Hant-TW" }, "zh-Hant-TW" } }, { "fr-CA", { { "de", "en-CA" }, "de" } }
        };
        for (const auto& [computer, projectAndStart] : starts) {
            CAPTURE(computer);
            std::vector<Language> languages;
            for (const std::string& code : projectAndStart.first)
                languages.push_back({ code, code });

            REQUIRE(Languages::Use(languages, { computer }));
            CHECK(Languages::GetCurrent().Code == projectAndStart.second);
        }
        Languages::Use({}, {});
    }

    TEST_CASE("All languages of the computer count, in their order") {
        const std::pair<Codes, const char*> starts[] = {
            { { "fr-FR", "de-AT", "pt" }, "de" }, { { "fr", "it" }, "en" }, { { "fr", "en-GB", "de" }, "en" }, { { "sv", "zh-TW", "de" }, "zh-Hant" }, { {}, "en" }, { { "", "de" }, "de" }
        };
        for (const auto& [computer, start] : starts) {
            CAPTURE(start);
            REQUIRE(Languages::Use(s_Four, computer));
            CHECK(Languages::GetCurrent().Code == start);
        }
        Languages::Use({}, {});
    }

    TEST_CASE("The name of a locale becomes the code of a language") {
        const std::pair<const char*, const char*> locales[] = {
            { "pt_BR.UTF-8", "pt-BR" }, { "de_DE@euro", "de-DE" }, { "zh_TW", "zh-TW" }, { "fr", "fr" }, { "C.UTF-8", "C" }, { "", "" }
        };
        for (const auto& [locale, code] : locales)
            CHECK(ConvertLocaleToCode(locale) == code);

        UsedLanguages used(ConvertLocaleToCode("C.UTF-8"));
        CHECK(Languages::GetCurrent().Code == "en");
    }

#ifdef THN_PLATFORM_LINUX
    TEST_CASE("The first locale that isn't empty counts") {
        const char* variables[] = { "LC_ALL", "LC_MESSAGES", "LANG", "LANGUAGE" };
        std::map<std::string, std::string> before;
        for (const char* variable : variables) {
            if (const char* value = std::getenv(variable))
                before[variable] = value;
            unsetenv(variable);
        }

        setenv("LC_ALL", "de_DE.UTF-8", 1);
        setenv("LC_MESSAGES", "pt_BR.UTF-8", 1);
        setenv("LANG", "fr_FR.UTF-8", 1);
        CHECK(GetComputerLanguages() == Codes { "de-DE" });
        setenv("LANGUAGE", "sv_SE:sv::en", 1);
        CHECK(GetComputerLanguages() == Codes { "sv-SE", "sv", "en", "de-DE" });
        setenv("LC_ALL", "C.UTF-8", 1);
        CHECK(GetComputerLanguages().empty());
        unsetenv("LANGUAGE");
        setenv("LC_ALL", "", 1);
        CHECK(GetComputerLanguages() == Codes { "pt-BR" });
        unsetenv("LC_MESSAGES");
        CHECK(GetComputerLanguages() == Codes { "fr-FR" });
        unsetenv("LANG");
        CHECK(GetComputerLanguages().empty());

        for (const char* variable : variables) {
            unsetenv(variable);
            if (before.count(variable) > 0)
                setenv(variable, before[variable].c_str(), 1);
        }
    }
#else
    TEST_CASE("The computer says its languages as codes, each once") {
        std::vector<Language> languages;
        for (const std::string& code : GetComputerLanguages())
            languages.push_back({ code, "Computer" });

        CHECK_FALSE(languages.empty());
        CHECK(Languages::FindProblems(languages).empty());
    }
#endif

    TEST_CASE("The game sets another one, and whoever listens hears it once") {
        UsedLanguages used("en");
        std::vector<std::string> heard;
        const Listener listener = Events::Listen<LanguageChanged>([&](const LanguageChanged&) { heard.push_back(Languages::GetCurrent().Name); });

        Languages::Set("DE");
        Languages::Set("de");
        CHECK(Languages::GetCurrent().Name == "Deutsch");
        CHECK(heard == std::vector<std::string> { "Deutsch" });
    }

    TEST_CASE("A listener can set another language, and all hear that one last") {
        UsedLanguages used("en");
        const Listener first = Events::Listen<LanguageChanged>([](const LanguageChanged&) {
            if (Languages::GetCurrent().Code == "de")
                Languages::Set("pt");
        });

        std::string lastHeard;
        const Listener second = Events::Listen<LanguageChanged>([&](const LanguageChanged&) { lastHeard = Languages::GetCurrent().Name; });

        Languages::Set("de");
        CHECK(Languages::GetCurrent().Code == "pt");
        CHECK(lastHeard == "Português");
    }

    TEST_CASE("A code that the project doesn't have is an error with the closest one, and changes nothing") {
        UsedLanguages used("de");
        int changes = 0;
        const Listener listener = Events::Listen<LanguageChanged>([&](const LanguageChanged&) { changes++; });

        ErrorLog log;
        Languages::Set("zh-Hans");
        Languages::Set("PT-BR");
        CHECK(Languages::GetCurrent().Code == "de");
        CHECK(changes == 0);
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("no language zh-Hans. Did you mean zh-Hant?") != std::string::npos);
        CHECK(log.Errors[1].find("no language PT-BR. Did you mean pt?") != std::string::npos);
    }

    TEST_CASE("Languages that can't be told apart or shown in a menu aren't used") {
        UsedLanguages used("de");
        const std::pair<Language, const char*> broken[] = {
            { { "", "French" }, "needs a Code" }, { { "pt_BR", "Brasil" }, "pt_BR isn't the code" }, { { "fr", "" }, "fr needs a Name" }, { { "DE", "Deutsch" }, "DE is there twice" }
        };
        for (const auto& [language, problem] : broken) {
            CAPTURE(problem);
            ErrorLog log;
            CHECK_FALSE(Languages::Use({ { "de", "Deutsch" }, language }, { "en" }));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(problem) != std::string::npos);
        }
        CHECK(Languages::GetAll() == s_Four);
        CHECK(Languages::GetCurrent().Code == "de");
    }
}
