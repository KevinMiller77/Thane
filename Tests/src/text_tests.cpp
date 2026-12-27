#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <utility>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Lap      );
    Str( Item     );
    Str( Player   );
    Str( Interact );
}

TEST_SUITE("Text") {
    TEST_CASE("Words without values stay as they are") {
        ErrorLog log;
        for (const char* words : { "Continue", "", "{Lap} {{ [b]x[/b] [[ }", "{" }) {
            CHECK(Text(words).Get() == words);
            CHECK(Text(words).GetRichText() == words);
        }
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A value is a number, a word or another text") {
        CHECK(Text("Lap {Lap} of {Laps}", { { Str::Lap, 3 }, { "Laps", 12u } }).Get() == "Lap 3 of 12");
        CHECK(Text("{Player} has {Item}", { { Str::Player, std::string("Ann") }, { Str::Item, Text("{Lap} keys", { { Str::Lap, 2 } }) } }).Get() == "Ann has 2 keys");
        CHECK(Text("Go", { { Str::Lap, 3 } }).Get() == "Go");
        CHECK(Text("{{{Lap}} {", { { Str::Lap, 3 } }).Get() == "{3} {");
    }

    TEST_CASE("A lone brace is shown, and the value and the picture behind it too") {
        ErrorLog log;
        const Text text("{ {Lap} [b]{Key.E}[/b] }", { { Str::Lap, 3 } });
        CHECK(text.Get() == "{ 3 [b]{Key.E}[/b] }");
        CHECK(text.GetRichText() == "{{ 3 [b]{Key.E}[/b] }");
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A number has as many digits as it needs, or as many as the text says") {
        const std::pair<double, std::string> numbers[] = { { 3.0, "3" }, { 100.0, "100" }, { 1.5, "1.5" }, { 2.0 / 3.0, "0.667" }, { -0.0001, "0" }, { -2.25, "-2.25" }, { 12000000.0, "12000000" } };
        for (const auto& [number, shown] : numbers)
            CHECK(Text("{Lap}", { { Str::Lap, number } }).Get() == shown);

        CHECK(Text("{Lap:1} {Lap:0} {Lap:2}", { { Str::Lap, 3.14159f } }).Get() == "3.1 3 3.14");
        CHECK(Text("{Lap:1}", { { Str::Lap, 3 } }).Get() == "3.0");
        CHECK(Text("{Lap:1}", { { Str::Lap, "third" } }).Get() == "third");
        CHECK(Text("{Lap:1}", { { Str::Lap, -0.04 } }).Get() == "0.0");
    }

    TEST_CASE("A half goes away from zero") {
        const std::pair<double, std::string> numbers[] = { { 0.5, "1" }, { 2.5, "3" }, { 3.5, "4" }, { -0.5, "-1" }, { -2.5, "-3" }, { 2.4, "2" } };
        for (const auto& [number, shown] : numbers)
            CHECK(Text("{Lap:0}", { { Str::Lap, number } }).Get() == shown);

        CHECK(Text("{Lap:1} {Lap:2}", { { Str::Lap, 0.125 } }).Get() == "0.1 0.13");
    }

    TEST_CASE("Large whole numbers and floats are shown as they were written") {
        const std::pair<TextValue, std::string> numbers[] = {
            { 9007199254740993, "9007199254740993" }, { std::numeric_limits<int64_t>::min(), "-9223372036854775808" },
            { std::numeric_limits<uint32_t>::max(), "4294967295" }, { 40000.1f, "40000.1" }, { 16777216.0f, "16777216" }, { 0.1f, "0.1" }
        };
        for (const auto& [number, shown] : numbers)
            CHECK(Text("{Lap}", { { Str::Lap, number } }).Get() == shown);
    }

    TEST_CASE("Not a number and without end are words, and equal to themselves") {
        const double noNumber = std::numeric_limits<double>::quiet_NaN(), endless = std::numeric_limits<double>::infinity();
        const std::pair<double, std::string> numbers[] = { { noNumber, "nan" }, { -noNumber, "nan" }, { endless, "inf" }, { -endless, "-inf" } };
        for (const auto& [number, shown] : numbers) {
            for (const char* words : { "{Lap}", "{Lap:1}" }) {
                CHECK(Text(words, { { Str::Lap, number } }).Get() == shown);
                CHECK(Text(words, { { Str::Lap, number } }) == Text(words, { { Str::Lap, number } }));
            }
        }
        CHECK_FALSE(Text("{Lap}", { { Str::Lap, noNumber } }) == Text("{Lap}", { { Str::Lap, 1.5 } }));
    }

    TEST_CASE("A player's word is shown as it is, and can't change the look or show a picture") {
        const Text text("[b]{Player}[/b] [{Player}", { { Str::Player, "[b]{Key.E}" } });
        CHECK(text.Get() == "[b][b]{Key.E}[/b] [[b]{Key.E}");
        CHECK(text.GetRichText() == "[b][[b]{{Key.E}[/b] [[[[b]{{Key.E}");

        const auto getBehindSign = [](const char* sign) { return Text("{Item}{Player}", { { Str::Item, Text(sign) }, { Str::Player, sign + std::string("Key.E}") } }).GetRichText(); };
        CHECK(getBehindSign("[") == "[[[[Key.E}");
        CHECK(getBehindSign("{") == "{{{{Key.E}");

        TextParams params;
        params.RichText = true;
        for (const std::string& shown : { text.GetRichText(), getBehindSign("{") })
            CHECK(LayoutText(shown, Font(), params).Prompts.empty());

        const Text item("{Item}", { { Str::Item, Text("[b]Sword[/b]") } });
        CHECK(item.GetRichText() == "[b]Sword[/b]");
    }

    TEST_CASE("An input or action stays for the picture, and a value of the same name wins with one warning") {
        ErrorLog errors;
        CHECK(Text("{Key.E} {Lap}", { { Str::Lap, 1 } }).GetRichText() == "{Key.E} 1");
        CHECK(errors.Errors.empty());

        WarningLog warnings;
        for (int i = 0; i < 2; i++)
            CHECK(Text("{Key.F}", { { "Key.F", 1 } }).GetRichText() == "1");
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("{Key.F}") != std::string::npos);
    }

    TEST_CASE("A name that nothing has is shown, with one error and the closest name") {
        ErrorLog log;
        const Text text("{Playr} wins", { { Str::Player, "Ann" }, { Str::Lap, 1 } });
        CHECK(text.Get() == "{Playr} wins");
        CHECK(text.GetRichText() == "{{Playr} wins");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Did you mean {Player}?") != std::string::npos);

        const Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ Str::Interact });
        Actions::Reset();
        Actions::Push(set);
        const std::pair<std::string, std::string> misspelled[] = { { "{Interct}", "{Interact}" }, { "{Key.Spcae}", "{Key.Space}" } };
        for (const auto& [words, closest] : misspelled) {
            log.Errors.clear();
            Text(words + " {Lap}", { { Str::Lap, 1 } }).Get();
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Did you mean " + closest + "?") != std::string::npos);
        }
        Actions::Reset();
    }

    TEST_CASE("Two texts are the same when their words, ID and values are") {
        const auto make = [](int lap) { return TextID("Laps", { { Str::Item, Text("{Lap}", { { Str::Lap, lap } }) } }); };
        CHECK(make(1) == make(1));
        CHECK_FALSE(make(1) == make(2));
        CHECK(Text("Go") == "Go");
        CHECK(TextID("Go").Get() == "Go");
        CHECK_FALSE(TextID("Go") == "Go");
        CHECK_FALSE(Text("{Lap}", { { Str::Lap, 1 } }) == Text("{Lap}", { { Str::Lap, "1" } }));
    }
}
