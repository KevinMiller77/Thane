#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <Storage/FieldsYAML.h>
#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Lap      );
    Str( Item     );
    Str( Player   );
    Str( Interact );

    struct Tire {
        Text Name;
        Fields( Name );
    };

    Text SaveAndLoad(const Text& text) {
        Text loaded;
        LoadValue(YAML::Load(YAML::Dump(SaveValue(text))), loaded);
        return loaded;
    }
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

        const Text doubled("{a {{b} [[ { {Lap}", { { Str::Lap, 3 } });
        CHECK(doubled.Get() == "{a {b} [[ { 3");
        CHECK(doubled.GetRichText() == "{{a {{b} [[ {{ 3");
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

    TEST_CASE("Numbers have the signs of the language, and words with digits stay as they are") {
        REQUIRE(Languages::Use({ { "en", "English" }, { "de", "Deutsch", ",", "." }, { "sv", "Svenska", ",", " " } }, { "en" }));
        const Text whole("{Lap}", { { Str::Lap, 12000 } });
        const Text half("{Lap:1}", { { Str::Lap, -1234567.25 } });
        CHECK(whole.Get() == "12000");
        CHECK(half.Get() == "-1234567.3");

        Languages::Set("sv");
        CHECK(half.Get() == "-1 234 567,3");

        Languages::Set("de");
        CHECK(whole.GetRichText() == "12.000");
        CHECK(half.Get() == "-1.234.567,3");

        const double endless = std::numeric_limits<double>::infinity();
        const std::pair<TextValue, std::string> numbers[] = {
            { 0, "0" }, { 999, "999" }, { -999, "-999" }, { 1000, "1.000" }, { -100000, "-100.000" }, { 0.5, "0,5" }, { 999.9999, "1.000" },
            { std::numeric_limits<int64_t>::min(), "-9.223.372.036.854.775.808" }, { -endless, "-inf" }, { "1234.5", "1234.5" }
        };
        for (const auto& [number, shown] : numbers)
            CHECK(Text("{Lap}", { { Str::Lap, number } }).Get() == shown);

        CHECK(YAML::Dump(SaveValue(half)).find("-1234567.25") != std::string::npos);
        Languages::Use({}, {});
    }

    TEST_CASE("A sign of more than one byte, such as a space that doesn't break a line, stands whole between the digits") {
        REQUIRE(Languages::Use({ { "fr", "Français", ",", "\u202F" }, { "pl", "Polski", "\u066B", "\u00A0" } }, { "fr" }));
        const Text half("{Lap:1}", { { Str::Lap, -1234567.25 } });
        CHECK(half.Get() == "-1\u202F234\u202F567,3");
        CHECK(half.GetRichText() == "-1\u202F234\u202F567,3");

        Languages::Set("pl");
        CHECK(half.Get() == "-1\u00A0234\u00A0567\u066B3");
        Languages::Use({}, {});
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

    TEST_CASE("An ID shows its own name, or the words beside it") {
        CHECK(TextID("Continue").Get() == "Continue");
        CHECK(TextID("Lap[b]", { { Str::Lap, 3 } }).GetRichText() == "Lap[[b]");

        Text text;
        text.Load(YAML::Load("{ ID: Laps, Text: \"Lap {Lap}\", Values: { Lap: 3 } }"));
        CHECK(text.GetID() == "Laps");
        CHECK(text.Get() == "Lap 3");
    }

    TEST_CASE("It is saved as it is written, and comes back the same") {
        const std::pair<Text, std::string> texts[] = {
            { "Continue", "Continue" },
            { "", "\"\"" },
            { "12", "12" },
            { TextID("Continue"), "ID: Continue" },
            { TextID("Place", { { Str::Lap, 2 } }), "ID: Place\nValues:\n  Lap: 2" },
            { Text("{Lap}", { { Str::Lap, 0.5 } }), "Text: \"{Lap}\"\nValues:\n  Lap: 0.5" }
        };
        for (const auto& [text, file] : texts) {
            CHECK(YAML::Dump(SaveValue(text)) == file);
            CHECK(SaveAndLoad(text) == text);
        }

        const TextValue values[] = { "12", 12, 0.1f, 40000.1f, 9007199254740993, 1.0e300, "", "true", "-1.5", "1e3", ".inf", "Nan", "Inf", "null", "~", "a: b", "one\ntwo", "010",
                                     Text("Sword"), TextID("Bow"), Text("{Lap}", { { Str::Lap, "7" } }), std::numeric_limits<double>::quiet_NaN(), -std::numeric_limits<double>::infinity() };
        for (const TextValue& value : values) {
            const Text text("{Item}", { { Str::Item, value } });
            CAPTURE(YAML::Dump(SaveValue(text)));
            CHECK(SaveAndLoad(text) == text);
        }

        CHECK(SaveAndLoad(Text("{Lap}", { { Str::Lap, 1.0e-310 } })).Get() == "0");
        Text byHand;
        byHand.Load(YAML::Load("{ Text: \"{Player} {Item}\", Values: { Player: Nan, Item: 1.50 } }"));
        CHECK(byHand.Get() == "Nan 1.5");

        Text beside;
        const YAML::Node both = YAML::Load("{ ID: Continue, Text: Go on }");
        beside.Load(both);
        CHECK(YAML::Dump(SaveValue(beside)) == "ID: Continue\nText: Go on");
    }

    TEST_CASE("In a struct it loads like any field, and a broken one is an error that leaves it alone") {
        Tire tire;
        LoadValue(YAML::Load("{ Name: { ID: Tires.Soft } }"), tire);
        CHECK(tire.Name == TextID("Tires.Soft"));

        for (const char* broken : { "[1, 2]", "{}", "{ Values: { Lap: 1 } }", "{ ID: [a, b] }", "{ ID: }", "{ Text: [1, 2] }", "{ ID: Soft, Text: { en: Soft } }",
                                    "{ ID: Soft, Values: 3 }", "{ ID: Soft, Values: [1] }", "{ ID: Soft, Values: { Lap: [1] } }", "{ ID: Soft, Values: { Lap: } }",
                                    "{ ID: Soft, Values: { [a]: 1 } }", "{ ID: Soft, Valeus: { Lap: 3 } }", "{ ID: Soft, Values: { Item: { ID: } } }" }) {
            CAPTURE(broken);
            std::string error;
            try {
                LoadValue(YAML::Load("\nName: " + std::string(broken)), tire);
            } catch (const YAML::Exception& exception) {
                error = exception.what();
            }
            CHECK(error.find("line 2") != std::string::npos);
            CHECK((error.find("Did you mean Values") != std::string::npos) == (std::string(broken).find("Valeus") != std::string::npos));
            CHECK(tire.Name == TextID("Tires.Soft"));
        }

        LoadValue(YAML::Load("{ Name: { ID: Soft, Text: , Values: } }"), tire);
        CHECK(tire.Name == TextID("Soft"));
    }

    TEST_CASE("A TextComponent doubles the signs in a player's name only when it is a rich text") {
        TextComponent text(Text("{Player}", { { Str::Player, "[b]" } }));
        CHECK(text.GetWords() == "[b]");
        text.RichText = true;
        CHECK(text.GetWords() == "[[b]");
    }

    TEST_CASE("A widget's value can be a text") {
        Live<Text> shown = "Paused";
        shown = [] { return Text("Lap {Lap}", { { Str::Lap, 2 } }); };
        shown.Update();
        CHECK(shown.Get().Get() == "Lap 2");
    }

    TEST_CASE("It knows whether another one only has other numbers in it") {
        const auto say = [](const Text& line) { return Text("Smith: {Line}", { { "Line", line } }); };
        CHECK_FALSE(say("Hello").HasOnlyOtherNumbers(say("Bye")));
        CHECK(say(Text("{N}", { { "N", 1 } })).HasOnlyOtherNumbers(say(Text("{N}", { { "N", 2.5f } }))));
        CHECK_FALSE(Text("{N}", { { "N", 1 } }).HasOnlyOtherNumbers(Text("{N}", { { "N", "one" } })));
        CHECK_FALSE(Text("{N}", { { "N", 1 } }).HasOnlyOtherNumbers(Text("{N}")));
    }
}
