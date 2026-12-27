#include "Languages.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>

#include <Core/ThaneCommon.h>
#include <Events/Events.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "PluralRules.h"
#include "TextTables.h"

namespace Thane {
    Str( en      );
    Str( English );

    LogStr( NoCode,    "a language needs a Code, such as en or pt-BR" );
    LogStr( WrongCode, " isn't the code of a language. It has only letters, digits and -, such as pt-BR" );
    LogStr( NoName,    " needs a Name, for the menu where the player chooses" );
    LogStr( Twice,     " is there twice" );
    LogStr( NoPoint,   " needs a DecimalPoint, such as \",\", or none for the usual one" );
    LogStr( SameSigns, " has the same sign as DecimalPoint and as Thousands, so 1.500 could be two numbers" );

    static constexpr char s_InEachCode[] = "abcdefghijklmnopqrstuvwxyz0123456789-";
    static constexpr char s_Digits[]     = "0123456789";

    struct OtherCodes {
        std::string_view Code;
        std::string_view InFull;
        std::string_view CountsAs;
    };

    static constexpr OtherCodes s_OtherCodes[] = {
        { "zh-cn", "zh-hans-cn", "zh-hans" },
        { "zh-sg", "zh-hans-sg", "zh-hans" },
        { "zh-tw", "zh-hant-tw", "zh-hant" },
        { "zh-hk", "zh-hant-hk", "zh-hant" },
        { "zh-mo", "zh-hant-mo", "zh-hant" },

        { "nb", "nb", "no" },
        { "nn", "nn", "no" }
    };

    static const std::vector<Language> s_WithoutProject = { { Str::en, Str::English } };

    static std::vector<Language> s_Languages = s_WithoutProject;
    static size_t s_Current = 0;

    static std::optional<size_t> FindIndexWhere(const std::vector<Language>& languages, const std::function<bool(const std::string&)>& isWanted) {
        const auto found = std::find_if(languages.begin(), languages.end(), [&](const Language& language) { return isWanted(ToLowercase(language.Code)); });
        return found != languages.end() ? std::optional<size_t>(found - languages.begin()) : std::nullopt;
    }

    static std::optional<size_t> FindIndexByCode(const std::vector<Language>& languages, const std::string& code) {
        return FindIndexWhere(languages, [wanted = ToLowercase(code)](const std::string& known) { return known == wanted; });
    }

    static OtherCodes FindOtherCodes(const std::string& code) {
        const auto found = std::find_if(std::begin(s_OtherCodes), std::end(s_OtherCodes), [&](const OtherCodes& other) { return other.Code == code; });
        return found != std::end(s_OtherCodes) ? *found : OtherCodes { code, code, "" };
    }

    static std::string FindBroaderCode(const std::string& code) {
        const size_t lastPart = code.rfind('-');
        return lastPart != std::string::npos ? code.substr(0, lastPart) : std::string(FindOtherCodes(code).CountsAs);
    }

    // The order of s_OtherCodes decides, not that of the project. So nb wins over nn
    static std::optional<size_t> FindIndexCountingAs(const std::vector<Language>& languages, const std::string& code) {
        for (const OtherCodes& other : s_OtherCodes) {
            if (other.CountsAs != code)
                continue;

            if (const std::optional<size_t> found = FindIndexWhere(languages, [&](const std::string& known) { return known == other.Code || known == other.InFull; }))
                return found;
        }

        return std::nullopt;
    }

    // A region has two letters or three digits. zh-Hant has none, because Hant is how it is written
    static std::string RemoveRegion(const std::string& code) {
        const size_t lastPart = code.rfind('-');
        if (lastPart == std::string::npos)
            return code;

        const std::string part = code.substr(lastPart + 1);
        const bool isRegion = part.size() == 2 || (part.size() == 3 && part.find_first_not_of(s_Digits) == std::string::npos);

        return isRegion ? code.substr(0, lastPart) : code;
    }

    // zh-TW looks for zh-Hant-TW, then zh-Hant, then zh. In the project, zh-TW counts as each of the first two
    static std::optional<size_t> FindSameOrBroader(const std::vector<Language>& languages, const std::string& computerLanguage) {
        if (const std::optional<size_t> exact = FindIndexByCode(languages, computerLanguage))
            return exact;

        for (std::string code(FindOtherCodes(ToLowercase(computerLanguage)).InFull); !code.empty(); code = FindBroaderCode(code)) {
            if (const std::optional<size_t> found = FindIndexWhere(languages, [&](const std::string& known) { return FindOtherCodes(known).InFull == code; }))
                return found;
            if (const std::optional<size_t> found = FindIndexCountingAs(languages, code))
                return found;
        }

        return std::nullopt;
    }

    // If there is none, another region counts, so en-GB takes en-US
    static std::optional<size_t> FindClosestTo(const std::vector<Language>& languages, const std::string& computerLanguage) {
        if (const std::optional<size_t> found = FindSameOrBroader(languages, computerLanguage))
            return found;

        std::vector<Language> withoutRegion = languages;
        for (Language& language : withoutRegion)
            language.Code = RemoveRegion(std::string(FindOtherCodes(ToLowercase(language.Code)).InFull));

        return FindSameOrBroader(withoutRegion, computerLanguage);
    }

    // The computer has them in the order in which the player likes them
    static size_t FindStartLanguage(const std::vector<Language>& languages, const std::vector<std::string>& computerLanguages) {
        for (const std::string& computerLanguage : computerLanguages) {
            if (const std::optional<size_t> found = FindClosestTo(languages, computerLanguage))
                return *found;
        }

        return 0;
    }

    std::vector<std::string> Languages::FindProblems(const std::vector<Language>& languages) {
        std::vector<std::string> problems;
        std::set<std::string> codes;

        for (const Language& language : languages) {
            const std::string code = ToLowercase(language.Code);
            if (code.empty())
                problems.push_back(LogStr::NoCode);
            else if (code.find_first_not_of(s_InEachCode) != std::string::npos)
                problems.push_back(language.Code + LogStr::WrongCode);
            else if (!codes.insert(code).second)
                problems.push_back(language.Code + LogStr::Twice);
            else if (language.Name.empty())
                problems.push_back(language.Code + LogStr::NoName);
            else if (language.DecimalPoint.empty())
                problems.push_back(language.Code + LogStr::NoPoint);
            else if (language.DecimalPoint == language.Thousands)
                problems.push_back(language.Code + LogStr::SameSigns);
        }

        return problems;
    }

    bool Languages::Use(const std::vector<Language>& languages, const std::vector<std::string>& computerLanguages) {
        const std::vector<std::string> problems = FindProblems(languages);
        for (const std::string& problem : problems)
            LOG_ERR("[Text] These languages aren't used: %s\n", problem.c_str());

        if (!problems.empty())
            return false;

        s_Languages = languages.empty() ? s_WithoutProject : languages;
        s_Current = FindStartLanguage(s_Languages, computerLanguages);
        TextTables::Forget();

        for (const Language& language : s_Languages) {
            if (!PluralRules::AreKnown(language.Code))
                LOG_WRN("[Text] The engine doesn't know which numbers are Few or Many in %s. One is used for 1, and Other for all else\n", language.Code.c_str());
        }

        return true;
    }

    void Languages::Set(const std::string& code) {
        const std::optional<size_t> wanted = FindIndex(code);
        if (!wanted) {
            LOG_ERR("[Text] The project has no language %s. Did you mean %s?\n", code.c_str(), FindClosestCode(code).c_str());
            return;
        }

        if (*wanted == s_Current)
            return;

        s_Current = *wanted;
        Events::Send(LanguageChanged());
    }

    const Language& Languages::GetCurrent() {
        return s_Languages[s_Current];
    }

    const std::vector<Language>& Languages::GetAll() {
        return s_Languages;
    }

    size_t Languages::GetCurrentIndex() {
        return s_Current;
    }

    std::optional<size_t> Languages::FindIndex(const std::string& code) {
        return FindIndexByCode(s_Languages, code);
    }

    const std::string& Languages::FindClosestCode(const std::string& code) {
        std::vector<std::string> codes;
        for (const Language& language : s_Languages)
            codes.push_back(ToLowercase(language.Code));

        return s_Languages[*FindIndex(FindClosest(ToLowercase(code), codes))].Code;
    }
}
