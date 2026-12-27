#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Text/PluralRules.h>
#include <Thane.h>

#include "warning_log.h"

using namespace Thane;

namespace {
    const std::vector<std::string> s_Numbers = { "0", "1", "2", "3", "5", "11", "12", "21", "22", "100", "101", "111", "1000000", "1.0", "0.5", "1.5" };

    const std::map<PluralForm, char> s_Letters = {
        { PluralForm::Zero, 'z' }, { PluralForm::One, '1' }, { PluralForm::Two, '2' }, { PluralForm::Few, 'f' }, { PluralForm::Many, 'm' }, { PluralForm::Other, '-' }
    };

    char FindLetter(const std::string& code, const std::string& number) {
        return s_Letters.at(PluralRules::FindForm(code, number));
    }
}

TEST_SUITE("PluralRules") {
    TEST_CASE("Each language has its own forms for the same numbers") {
        const std::pair<const char*, const char*> languages[] = {
            { "ja", "----------------" }, { "en", "-1--------------" }, { "da", "-1-----------111" }, { "tr", "-1-----------1--" }, { "hi", "11-----------11-" },
            { "fr", "11----------m111" }, { "it", "-1----------m---" }, { "es", "-1----------m1--" }, { "ru", "m1ffmmm1fm1mm---" }, { "pl", "m1ffmmmmfmmmm---" },
            { "cs", "-1ff---------mmm" }, { "hr", "-1ff---1f-1-----" }, { "sl", "-12f------1--fff" }, { "ro", "f1fffff---ff-fff" }, { "lt", "-1fff--1f-1--1mm" },
            { "lv", "z1---zz1-z1zz1--" }, { "he", "-12-----------1-" }, { "ar", "z12ffmmmm--m-1--" }
        };
        for (const auto& [code, expected] : languages) {
            CAPTURE(code);
            std::string found;
            for (const std::string& number : s_Numbers)
                found += FindLetter(code, number);

            CHECK(found == expected);
            CHECK(PluralRules::AreKnown(code));
        }
    }

    TEST_CASE("A language lists each form that a number can take") {
        for (const char* code : { "ja", "en", "da", "hi", "fr", "it", "es", "ru", "pl", "cs", "hr", "sl", "ro", "lt", "lv", "he", "ar", "tlh" }) {
            CAPTURE(code);
            const std::vector<PluralForm>& listed = PluralRules::GetForms(code);
            for (const std::string& number : s_Numbers)
                CHECK(std::count(listed.begin(), listed.end(), PluralRules::FindForm(code, number)) == 1);
        }
    }

    TEST_CASE("A region has the rule of its language, or one of its own") {
        CHECK(FindLetter("PL-pl", "3") == 'f');
        CHECK(FindLetter("zh-Hant-TW", "1") == '-');
        CHECK(FindLetter("pt-BR", "0") == '1');
        CHECK(FindLetter("pt-PT", "0") == '-');
    }

    TEST_CASE("Numbers can be long or below zero, and words are Other") {
        CHECK(FindLetter("ru", "9223372036854775801") == '1');
        CHECK(FindLetter("en", "10000000001") == '-');
        CHECK(FindLetter("en", "-1") == '1');
        for (const char* word : { "nan", "inf", "-inf", "", "-" })
            CHECK(FindLetter("en", word) == '-');
    }

    TEST_CASE("Without a rule, One is for 1 and Other for all else, with a warning at the start") {
        CHECK_FALSE(PluralRules::AreKnown("tlh"));
        CHECK(FindLetter("tlh", "1") == '1');
        for (const char* number : { "0", "2", "11", "21", "1.5" })
            CHECK(FindLetter("tlh", number) == '-');

        WarningLog log;
        REQUIRE(Languages::Use({ { "en", "English" }, { "tlh", "tlhIngan Hol" }, { "de", "Deutsch" } }, { "en" }));
        Languages::Set("tlh");
        Languages::Use({}, {});
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("The engine doesn't know which numbers are Few or Many in tlh. One is used for 1, and Other for all else") != std::string::npos);
    }
}
