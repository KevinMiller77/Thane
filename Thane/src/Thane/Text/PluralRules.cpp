#include "PluralRules.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>

#include <Utils/StringOps.h>

namespace Thane {
    static constexpr char s_InEachWhole[] = "0123456789";

    static constexpr size_t s_MostWholeDigits = 9;
    static constexpr uint64_t s_AboveMostWhole = 1000000000;
    static constexpr uint64_t s_Million = 1000000;

    struct ShownNumber {
        uint64_t Whole = 0;
        uint64_t Fraction = 0;
        size_t FractionDigits = 0;

        bool IsWritten(uint64_t number) const { return Whole == number && FractionDigits == 0; }
        bool IsWorth(uint64_t number) const { return Whole == number && Fraction == 0; }

        bool IsWhole() const { return Fraction == 0; }
        bool HasNoPoint() const { return FractionDigits == 0; }
    };

    struct PluralRule {
        std::vector<std::string_view> Codes;
        std::vector<PluralForm> Forms;
        PluralForm (*Find)(const ShownNumber& number);
    };

    static bool IsBetween(uint64_t number, uint64_t first, uint64_t last) {
        return number >= first && number <= last;
    }

    static bool EndsWithOne(uint64_t number) {
        return number % 10 == 1 && number % 100 != 11;
    }

    static bool EndsWithTwoToFour(uint64_t number) {
        return IsBetween(number % 10, 2, 4) && !IsBetween(number % 100, 12, 14);
    }

    static PluralForm FindOneOrOther(bool isOne) {
        return isOne ? PluralForm::One : PluralForm::Other;
    }

    // Millions are Many in the languages that say "a million of laps"
    static PluralForm FindOneOrMillions(const ShownNumber& number, bool isOne) {
        const bool isMillions = number.HasNoPoint() && number.Whole != 0 && number.Whole % s_Million == 0;
        return isMillions ? PluralForm::Many : FindOneOrOther(isOne);
    }

    static PluralForm FindInJapanese(const ShownNumber& number) {
        return PluralForm::Other;
    }

    static PluralForm FindInEnglish(const ShownNumber& number) {
        return FindOneOrOther(number.IsWritten(1));
    }

    static PluralForm FindInTurkish(const ShownNumber& number) {
        return FindOneOrOther(number.IsWorth(1));
    }

    static PluralForm FindInFrench(const ShownNumber& number) {
        return FindOneOrMillions(number, number.Whole <= 1);
    }

    static PluralForm FindInItalian(const ShownNumber& number) {
        return FindOneOrMillions(number, number.IsWritten(1));
    }

    static PluralForm FindInSpanish(const ShownNumber& number) {
        return FindOneOrMillions(number, number.IsWorth(1));
    }

    static PluralForm FindInRussian(const ShownNumber& number) {
        if (!number.HasNoPoint())
            return PluralForm::Other;
        if (EndsWithOne(number.Whole))
            return PluralForm::One;

        return EndsWithTwoToFour(number.Whole) ? PluralForm::Few : PluralForm::Many;
    }

    static PluralForm FindInPolish(const ShownNumber& number) {
        if (!number.HasNoPoint())
            return PluralForm::Other;
        if (number.Whole == 1)
            return PluralForm::One;

        return EndsWithTwoToFour(number.Whole) ? PluralForm::Few : PluralForm::Many;
    }

    static PluralForm FindInArabic(const ShownNumber& number) {
        if (!number.IsWhole())
            return PluralForm::Other;
        if (number.Whole == 0)
            return PluralForm::Zero;
        if (number.Whole == 2)
            return PluralForm::Two;

        const uint64_t lastTwo = number.Whole % 100;
        if (IsBetween(lastTwo, 3, 10))
            return PluralForm::Few;

        return lastTwo >= 11 ? PluralForm::Many : FindOneOrOther(number.Whole == 1);
    }

    static const PluralRule s_Rules[] = {
        { { "ja", "ko", "zh", "vi", "th", "id", "ms" }, { PluralForm::Other }, FindInJapanese },

        { { "en", "de", "nl", "sv", "fi", "et" }, { PluralForm::One, PluralForm::Other }, FindInEnglish },
        { { "no", "nb", "nn", "hu", "tr", "bg", "el" }, { PluralForm::One, PluralForm::Other }, FindInTurkish },

        { { "fr", "pt" }, { PluralForm::One, PluralForm::Many, PluralForm::Other }, FindInFrench },
        { { "it", "ca", "pt-pt" }, { PluralForm::One, PluralForm::Many, PluralForm::Other }, FindInItalian },
        { { "es" }, { PluralForm::One, PluralForm::Many, PluralForm::Other }, FindInSpanish },

        { { "ru", "uk" }, { PluralForm::One, PluralForm::Few, PluralForm::Many, PluralForm::Other }, FindInRussian },
        { { "pl" }, { PluralForm::One, PluralForm::Few, PluralForm::Many, PluralForm::Other }, FindInPolish },

        { { "ar" }, { PluralForm::Zero, PluralForm::One, PluralForm::Two, PluralForm::Few, PluralForm::Many, PluralForm::Other }, FindInArabic }
    };

    static const PluralRule s_UnknownRule = { {}, { PluralForm::One, PluralForm::Other }, FindInEnglish };

    // pt-BR takes the rule of pt if it has none of its own
    static const PluralRule& FindRule(const std::string& languageCode) {
        std::string code = ToLowercase(languageCode);
        while (!code.empty()) {
            for (const PluralRule& rule : s_Rules) {
                if (std::find(rule.Codes.begin(), rule.Codes.end(), code) != rule.Codes.end())
                    return rule;
            }

            const size_t lastPart = code.rfind('-');
            code.resize(lastPart != std::string::npos ? lastPart : 0);
        }

        return s_UnknownRule;
    }

    // The rules only need the last digits of a long number, and that it is a long one
    static uint64_t ReadWhole(const std::string& digits) {
        if (digits.size() <= s_MostWholeDigits)
            return std::stoull(digits);

        return s_AboveMostWhole + std::stoull(digits.substr(digits.size() - s_MostWholeDigits));
    }

    bool PluralRules::AreKnown(const std::string& languageCode) {
        return &FindRule(languageCode) != &s_UnknownRule;
    }

    const std::vector<PluralForm>& PluralRules::GetForms(const std::string& languageCode) {
        return FindRule(languageCode).Forms;
    }

    // The digits count: it is 1 lap, but 1.0 laps. The number has a point here in every language
    PluralForm PluralRules::FindForm(const std::string& languageCode, const std::string& shownNumber) {
        const std::string digits = shownNumber.substr(shownNumber.starts_with('-') ? 1 : 0);
        const size_t point = std::min(digits.find('.'), digits.size());
        const std::string whole = digits.substr(0, point);
        if (whole.empty() || whole.find_first_not_of(s_InEachWhole) != std::string::npos)
            return PluralForm::Other;

        ShownNumber number;
        number.Whole = ReadWhole(whole);
        if (point < digits.size()) {
            const std::string fraction = digits.substr(point + 1);
            number.Fraction = ReadWhole(fraction);
            number.FractionDigits = fraction.size();
        }

        return FindRule(languageCode).Find(number);
    }
}
