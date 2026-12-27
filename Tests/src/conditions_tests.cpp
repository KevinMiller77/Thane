#include <doctest/doctest.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Storage/Conditions.h>

using namespace Thane;

namespace {
    const std::map<std::string, Variables::Value> s_Values = {
        { "Gold", 20 }, { "Lap", 1.5f }, { "PitStop", false }, { "Job", std::string("Open") }, { "Code", std::string("20") }, { "Place", Vec2f(1.0f, 2.0f) },
        { "Spot", Vec3f(1.0f, 2.0f, 3.0f) }, { "Large", 16777217 }
    };

    const std::map<std::string, std::optional<Variables::Value>> s_Known(s_Values.begin(), s_Values.end());

    Conditions Load(const std::string& text) {
        Conditions conditions;
        conditions.Load(YAML::Load(text));
        return conditions;
    }

    std::optional<Variables::Value> FindValue(const std::string& name) {
        const auto found = s_Values.find(name);
        return found != s_Values.end() ? std::optional(found->second) : std::nullopt;
    }

    bool IsTrueInFile(const std::string& text) {
        return Load(text).AreTrue(FindValue);
    }
}

TEST_SUITE("Conditions") {
    TEST_CASE("Each sign and each kind") {
        for (const char* text : { "Gold: 20", "Gold: \">= 20\"", "Gold: \"<=20\"", "Gold: \"> 19.5\"", "Gold: \"< 21\"", "Gold: \"!= 3\"", "Gold: \"== 20\"", "Gold: 20.0",
                                  "Lap: 1.5", "Lap: \"> 1\"", "PitStop: false", "PitStop: \"!= true\"", "Job: Open", "Job: \"!= Done\"", "Code: \"20\"", "Code: '== \"20\"'",
                                  "Code: '!= \"\"'", "Place: [1, 2]", "Place: \"!= [1, 3]\"", "Spot: [1, 2, 3]", "Large: \"> 16777216\"", "Large: \"!= 16777216\"" }) {
            CAPTURE(text);
            CHECK(IsTrueInFile(text));
            CHECK(Load(text).FindMistakes(s_Known).empty());
        }

        for (const char* text : { "Gold: 21", "Gold: \"> 20\"", "Gold: \"< 20\"", "Gold: \"!= 20\"", "Gold: \">= 21\"", "Gold: \"<= 19\"", "Gold: \"== 19\"", "Lap: \">= 2\"", "Lap: \"<= 1\"", "Spot: [1, 2, 4]", "Large: 16777216", "PitStop: true", "Job: open", "Code: '!= \"20\"'", "Place: [1, 3]" }) {
            CAPTURE(text);
            CHECK_FALSE(IsTrueInFile(text));
            CHECK(Load(text).FindMistakes(s_Known).empty());
        }
    }

    TEST_CASE("All in a map have to be true, and one map in a list is enough") {
        CHECK(IsTrueInFile("{ Gold: \">= 20\", PitStop: false }"));
        CHECK_FALSE(IsTrueInFile("{ Gold: \">= 20\", PitStop: true }"));
        CHECK(IsTrueInFile("[{ Gold: 3 }, { PitStop: false }]"));
        CHECK_FALSE(IsTrueInFile("[{ Gold: 3 }, { PitStop: true }]"));

        CHECK(IsTrueInFile("{}"));
        CHECK(IsTrueInFile("[]"));
        CHECK(Conditions().AreTrue(FindValue));
    }

    TEST_CASE("A list of signs is a range, and all of it has to be true") {
        CHECK(IsTrueInFile("Gold: [\">= 10\", \"<= 50\"]"));
        CHECK(IsTrueInFile("Gold: [\"> 10\", \"!= 15\", \"!= 18\"]"));
        CHECK_FALSE(IsTrueInFile("Gold: [\">= 10\", \"< 20\"]"));
        CHECK_FALSE(IsTrueInFile("Gold: [\"> 20\", \"<= 50\"]"));
        CHECK(IsTrueInFile("Place: [\"!= [1, 3]\", \"!= [2, 2]\"]"));

        const std::string saved = "{ Gold: [\">= 10\", \"== 20\"], Place: [1, 2] }";
        YAML::Node data;
        Load(saved).Save(data);
        CHECK(data["Gold"].size() == 2);
        CHECK(data["Gold"][0].Scalar() == ">= 10");
        CHECK(data["Gold"][1].Scalar() == "== 20");
        CHECK(data["Place"].size() == 2);
        CHECK(IsTrueInFile(YAML::Dump(data)));

        Conditions made;
        made.Add("Gold", Compare::Greater, 10);
        made.Add("PitStop", Compare::Equal, false);
        made.Add("Gold", Compare::Less, 50);
        CHECK(made.FindSaveProblem().empty());
        made.Save(data);
        CHECK(YAML::Dump(data) == "Gold:\n  - \"> 10\"\n  - < 50\nPitStop: false");
        CHECK_FALSE(IsTrueInFile("{ Gold: [\"> 10\", \"< 20\"], PitStop: false }"));
    }

    TEST_CASE("Loading leaves the file's data as it was") {
        const YAML::Node data = YAML::Load("Gold: \">= 20\"");
        Conditions conditions;
        conditions.Load(data);
        CHECK(data["Gold"].Scalar() == ">= 20");
    }

    TEST_CASE("One that can't be answered is false with any sign") {
        for (const char* text : { "Gld: 20", "Gld: \"!= 20\"", "Gold: many", "Gold: \"!= many\"", "PitStop: 0", "Job: \"> Done\"" }) {
            CAPTURE(text);
            CHECK_FALSE(IsTrueInFile(text));
        }
    }

    TEST_CASE("Only what is needed is asked for") {
        std::string asked;
        const auto findValue = [&](const std::string& name) {
            asked += name + " ";
            return FindValue(name);
        };

        Load("[{ Gold: 3, Job: Open }, { PitStop: false }, { Lap: 1 }]").AreTrue(findValue);
        CHECK(asked == "Gold PitStop ");
    }

    TEST_CASE("A mistake has its line and the closest name, and the others still count") {
        const std::vector<std::pair<std::string, std::string>> mistakes = {
            { "Gld: 20", "Gld isn't a known variable. Did you mean Gold?" },
            { "Gld: \"!= 20\"", "Gld isn't a known variable" },
            { "Gold: many", "Gold is a whole number, and can't be compared with a text" },
            { "Gold: \"!= many\"", "Gold is a whole number, and can't be compared with a text" },
            { "Gold: \"20\"", "Gold is a whole number, and can't be compared with a text" },
            { "PitStop: 0", "PitStop is true or false, and can't be compared with a whole number" },
            { "Job: \"> Done\"", "Job: only numbers can be greater or less" },
            { "Place: \">= [1, 2]\"", "Place: only numbers can be greater or less" }
        };

        for (const auto& [text, expected] : mistakes) {
            CAPTURE(text);
            const Conditions conditions = Load("- Lap: 1.5\n- " + text);
            const std::vector<FileMistake> found = conditions.FindMistakes(s_Known);
            REQUIRE(found.size() == 1);
            CHECK(found[0].Line == 2);
            CHECK(found[0].Problem.find(expected) == 0);

            CHECK(conditions.AreTrue(FindValue));
            CHECK_FALSE(IsTrueInFile(text));
        }
    }

    TEST_CASE("A known name whose kind nobody knows is no mistake") {
        CHECK(Load("{ Gold: many, Gld: 3 }").FindMistakes({ { "Gold", std::nullopt } }).size() == 1);
    }

    TEST_CASE("What can't be read is an error, and what was there stays") {
        const std::vector<std::pair<std::string, std::string>> broken = {
            { "Gold", "conditions are a map" }, { "~", "conditions are a map" }, { "[Gold]", "conditions are a map" },
            { "Gold:", "Gold needs a value" }, { "Gold: \">=\"", "Gold needs a value" }, { "Gold: { Job: 3 }", "Gold needs a value" }, { "Gold: \"== { a: b }\"", "Gold needs a value" },
            { "Gold: != 3", "Gold needs quotes around a value that begins with !" }, { "Gold: !=3", "Gold needs quotes" }, { "{ Gold: != 3 }", "Gold needs quotes" },
            { "PitStop: != true", "PitStop needs quotes" }, { "Gold: \"== !x 3\"", "Gold needs quotes" }, { "Job: [Open, Done]", "Job needs a value" }, { "Job: [Open, Done, Lost]", "Job needs a value" },
            { "!{ PitStop: true }", "a ! in front" }, { "! { PitStop: true }", "a ! in front" }, { "!Not { PitStop: true }", "a ! in front" }, { "! {}", "a ! in front" }, { "![{ PitStop: true }]", "a ! in front" },
            { "[!{ PitStop: true }]", "a ! in front" }, { "[{ Gold: 3 }, ! { PitStop: true }]", "a ! in front" }, { "[!Not { PitStop: true }]", "a ! in front" }, { "Place: ![1, 2]", "Place needs quotes" },
            { "Job: \"!= Team #1\"", "Job has a # in it" }, { "Job: = Open", "Job begins with no known sign" }, { "Job: \"=> Open\"", "Job begins with no known sign" }, { "Job: \"! Open\"", "Job begins with no known sign" },
            { "{ !Not PitStop: true }", "a ! in front" }, { "!Not PitStop: true", "a ! in front" }, { "[{ !Not PitStop: true }]", "a ! in front" },
            { "Job: '!= \"Big\" Joe'", "Job has more after the closing quote" }, { "Job: '!= \"Team\" #1'", "Job has more after" }, { "Job: '!= \"Big\", \"Joe\"'", "Job has more after" }, { "Job: \"== 'Big' Joe\"", "Job has more after" },
            { "Gold: \"= 3\"", "Gold begins with no known sign" }, { "Gold: \">= = 3\"", "Gold begins with no known sign" }, { "Gold: \"== [1\"", "" }, { "[a]: 3", "the name of a variable is a word" }, { "{ Gold: \"> 1\", Gold: \"< 9\" }", "Gold is there twice" },
            { "Gold: [\"> 1\", 9]", "Gold has a list, and each one in it needs a sign" }, { "Gold: [\"> 1\", \"=> 9\"]", "Gold begins with no known sign" }, { "Gold: [!= 1]", "Gold needs quotes" }
        };

        for (const auto& [text, expected] : broken) {
            CAPTURE(text);
            Conditions conditions = Load("Gold: 3");
            try {
                conditions.Load(YAML::Load(text));
                FAIL("It was read");
            } catch (const YAML::Exception& error) {
                CHECK(error.msg.find(expected) == 0);
                CHECK(error.mark.line == 0);
            }
            CHECK_FALSE(conditions.AreTrue(FindValue));
        }
    }

    TEST_CASE("Saved conditions are written as a person would, and come back as they were") {
        const std::vector<std::pair<std::string, std::string>> texts = {
            { "{Gold: \">= 20\", PitStop: false}", "{Gold: \">= 20\", PitStop: false}" },
            { "[{Gold: 3}, {Job: \"!= Open\"}]", "[{Gold: 3}, {Job: \"!= \\\"Open\\\"\"}]" },
            { "[{Gold: 3}]", "{Gold: 3}" },
            { "{Lap: \"< 2.0\"}", "{Lap: < 2.0}" },
            { "{Code: \"!= \\\"20\\\"\"}", "{Code: \"!= \\\"20\\\"\"}" },
            { "{Job: \"== \\\"> 3\\\"\"}", "{Job: == \"> 3\"}" },
            { "{Place: \"!= [1, 3]\"}", "{Place: \"!= [1, 3]\"}" },
            { "{Job: '== \"= Open\"'}", "{Job: == \"= Open\"}" },
            { "{Job: '== \"!Open\"'}", "{Job: == \"!Open\"}" },
            { "{Job: '!= \"Team #1\"'}", "{Job: \"!= \\\"Team #1\\\"\"}" },
            { "{Job: \"Team #1\"}", "{Job: \"Team #1\"}" },
            { "{}", "{}" }
        };

        for (const auto& [text, expected] : texts) {
            CAPTURE(text);
            YAML::Node saved;
            Load(text).Save(saved);

            YAML::Emitter written;
            written << YAML::Flow << saved;
            CHECK(std::string(written.c_str()) == expected);
            CHECK(Load(written.c_str()).AreTrue(FindValue) == IsTrueInFile(text));
            CHECK(Load(written.c_str()).FindMistakes(s_Known).size() == Load(text).FindMistakes(s_Known).size());
        }
    }
}
