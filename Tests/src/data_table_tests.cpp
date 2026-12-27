#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    const std::string s_Tires = "Row: Shop.Tire\nRows:\n";

    struct TableFile {
        TempFolder Folder;
        std::filesystem::path Path = Folder / "Tires.thebble";

        TableFile() { AssetTypes::RegisterEngineTypes(); }

        Ref<DataTable> Load(const std::string& data) {
            std::string text = "Thebble: 1\nType: DataTable\nId: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nData:\n";
            for (size_t start = 0, end = 0; start < data.size(); start = end + 1) {
                end = std::min(data.find('\n', start), data.size());
                text += "  " + data.substr(start, end - start) + "\n";
            }

            REQUIRE(SaveFile(Path, text));
            return AssetFile::Load<DataTable>(Path);
        }
    };

    std::string ReadFile(const std::filesystem::path& path) {
        std::string text;
        REQUIRE(LoadFile(path, text));
        return text;
    }

    void CheckMistake(const std::string& data, const std::string& expected, size_t rowCount) {
        CAPTURE(data);
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = file.Load(data);
        REQUIRE(table);
        CHECK(table->GetRows().size() == rowCount);
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);

        const std::string before = ReadFile(file.Path);
        CHECK_FALSE(AssetFile::Save(*table, file.Path));
        CHECK(log.Errors.size() == 2);
        CHECK(log.Errors.back().find("Correct them first") != std::string::npos);
        CHECK(ReadFile(file.Path) == before);
    }
}

TEST_SUITE("DataTable") {
    TEST_CASE("What a file has stays when it is saved, also what the struct doesn't know") {
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = file.Load(s_Tires + "  Soft: { Grp: 2, Laps: many, Label: \"3\", Name: { ID: Tires.Soft }, Marks: [\"true\", \"red\", true], Deep: { A: { B: \"4\" } } }");
        REQUIRE(table);
        REQUIRE(AssetFile::Save(*table, file.Path));

        const std::string saved = ReadFile(file.Path);
        CAPTURE(saved);
        CHECK(saved.find("Soft: {Grp: 2, Laps: many, Label: !<tag:yaml.org,2002:str> 3, Name: {ID: Tires.Soft}, ") != std::string::npos);
        CHECK(saved.find("Marks: [!<tag:yaml.org,2002:str> true, red, true], Deep: {A: {B: !<tag:yaml.org,2002:str> 4}}}") != std::string::npos);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A table without rows is fine") {
        for (const std::string& data : { "", "{}", "Row: Shop.Tire", "Row: Shop.Tire\nRows:", "Row: Shop.Tire\nRows: {}" }) {
            CAPTURE(data);
            TableFile file;
            ErrorLog log;
            const Ref<DataTable> table = file.Load(data);
            REQUIRE(table);
            CHECK(table->GetRows().empty());
            CHECK(AssetFile::Save(*table, file.Path));

            const Ref<DataTable> again = AssetFile::Load<DataTable>(file.Path);
            REQUIRE(again);
            CHECK(again->GetRowType() == table->GetRowType());
            CHECK(AssetFile::Save(*again, file.Path));
            CHECK(log.Errors.empty());
        }
    }

    TEST_CASE("A mistake is one error with its line, the other rows are there, and the file isn't saved over") {
        CheckMistake(s_Tires + "  Soft: { Laps: 1 }\n  Hard: {}\n  Soft: { Laps: 2 }", "Tires.thebble, line 10: Soft is there twice. The first one is used, in line 8", 2);
        CheckMistake(s_Tires + "  Soft:\n  Hard: {}\n  Soft: {}", "line 8: Soft needs its fields", 2);
        CheckMistake(s_Tires + "  Soft: [1]\n  Hard: {}", "line 8: Soft needs its fields", 1);
        CheckMistake(s_Tires + "  Soft: 3\n  Hard: {}", "line 8: Soft needs its fields", 1);
        CheckMistake(s_Tires + "  ~: {}\n  Hard: {}", "line 8: an ID is a word", 1);

        CheckMistake("Rows:\n  Soft: {}", "line 6: a data table needs a Row", 1);
        CheckMistake("Row: [Tire]\nRows:\n  Soft: {}", "a data table needs a Row", 1);
        CheckMistake("Row:\nRows:\n  Soft: {}", "a data table needs a Row", 1);
        CheckMistake("Rwo: Shop.Tire\nRows:\n  Soft: {}", "line 6: Rwo isn't known in a DataTable. Did you mean Row?", 1);
        CheckMistake("Row: Shop.Tire\nROWS:\n  Soft: {}", "line 7: ROWS isn't known in a DataTable. Did you mean Rows?", 0);
        CheckMistake("Row: Shop.Tire\nRow: Shop.Cup\nRows:\n  Soft: {}", "line 7: Row is there twice", 1);
        CheckMistake("Row: [Tire]", "a data table needs a Row", 0);
        CheckMistake("Colour: 3\nRow: Shop.Tire\nRows:\n  Soft: {}", "line 6: Colour isn't known in a DataTable\n", 1);
    }

    TEST_CASE("Two mistakes are both errors, and a missing Row is one of them") {
        TableFile file;
        ErrorLog log;
        REQUIRE(file.Load("Rows:\n  Soft: {}\nRows:\n  Hard: {}"));
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("line 8: Rows is there twice") != std::string::npos);
        CHECK(log.Errors[1].find("a data table needs a Row") != std::string::npos);
    }

    TEST_CASE("An empty Row or Rows doesn't hide a right one below it") {
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = file.Load("Row:\nRows:\nRow: Shop.Tire\nRows:\n  Soft: {}");
        REQUIRE(table);
        CHECK(table->GetRowType() == "Shop.Tire");
        CHECK(table->GetRows().size() == 1);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Data and Rows that aren't a map are one error, and there is no table") {
        for (const std::string& data : { "[Soft]", "Soft", "Row: Shop.Tire\nRows: [Soft]", "Row: Shop.Tire\nRows: Soft" }) {
            CAPTURE(data);
            TableFile file;
            ErrorLog log;
            CHECK_FALSE(file.Load(data));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("must be a map") != std::string::npos);
        }
    }
}
