#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace Shop {
    Str( Worth );

    struct Tire {
        Text Name;
        float Grip = 1.0f;
        int Laps = 20;
        std::string Label;
    };

    struct Medal {
        AssetRef<Sprite> Icon;
    };

    struct Cup {
        int Races = 4;
    };

    struct Coin {
        int Worth = 1;

        void Save(YAML::Node& data) const {
            if (Worth < 0)
                data = Worth;
            else if (Worth != 1)
                data[Str::Worth] = Worth;
        }

        void Load(const YAML::Node& data) {
            if (data[Str::Worth])
                Worth = data[Str::Worth].as<int>();
        }
    };

    static_assert(IsRowType<Tire> && IsRowType<Coin>);
    static_assert(!IsRowType<int> && !IsRowType<std::string> && !IsRowType<Vec2f> && !IsRowType<std::vector<Tire>>);
}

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

    std::string Write(const DataTable& table) {
        YAML::Node data;
        table.Serialize(data);
        return YAML::Dump(data);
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
    TEST_CASE("Rows made in code are in the file, in the order they were set") {
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = CreateRef<DataTable>();
        table->Set("Soft", Shop::Tire { .Name = "Soft one", .Grip = 1.5f });
        table->Set("Hard", Shop::Tire { .Laps = 40, .Label = "3" });
        table->Set("null", Shop::Tire {});
        table->Set("Soft", Shop::Tire { .Name = "Softer", .Grip = 2.0f });
        REQUIRE(AssetFile::Save(*table, file.Path));
        CHECK_FALSE(table->IsDirty());

        const Ref<DataTable> loaded = AssetFile::Load<DataTable>(file.Path);
        REQUIRE(loaded);
        CHECK(loaded->GetRowType() == "Shop.Tire");
        REQUIRE(loaded->GetRows().size() == 3);
        CHECK(loaded->GetRows()[0].ID == "Soft");
        CHECK(loaded->GetRows()[1].ID == "Hard");
        CHECK(loaded->GetRows()[2].ID == "null");

        Shop::Tire soft;
        LoadValue(loaded->GetRows()[0].GetFields(), soft);
        CHECK(soft.Name == "Softer");
        CHECK(soft.Grip == 2.0f);
        CHECK(Write(*loaded) == Write(*table));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("AssetManager saves a table from code, and an asset that only a row links to") {
        AssetTypes::RegisterEngineTypes();
        TempFolder folder;
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));

        ErrorLog log;
        const Ref<DataTable> table = CreateRef<DataTable>();
        table->Set("Gold", Shop::Medal { .Icon = CreateRef<Sprite>() });
        CHECK(AssetManager::Save(table, "Medals.thebble"));
        CHECK(AssetManager::GetAll().size() == 2);

        REQUIRE(AssetManager::Open(folder.Path(), "raw"));
        const Ref<DataTable> loaded = AssetManager::Load<DataTable>("Medals");
        REQUIRE(loaded->GetRows().size() == 1);
        Shop::Medal gold;
        LoadValue(loaded->GetRows()[0].GetFields(), gold);
        CHECK(gold.Icon.Get());
        CHECK(log.Errors.empty());

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("AssetManager writes the file again if the order of the rows is another, and leaves it alone if nothing is") {
        TableFile file;
        std::filesystem::create_directories(file.Folder / "assets");
        const std::filesystem::path path = file.Folder / "assets/Tires.thebble";

        const auto saveRows = [&](const std::vector<std::string>& ids) {
            REQUIRE(AssetManager::Open(file.Folder.Path(), "raw"));
            const Ref<DataTable> table = CreateRef<DataTable>();
            for (const std::string& id : ids)
                table->Set(id, Shop::Tire { .Name = id });

            CHECK(AssetManager::Save(table, "Tires.thebble"));
        };

        saveRows({ "Soft", "Hard" });
        const std::string written = ReadFile(path) + "# By hand\n";
        REQUIRE(SaveFile(path, written));
        saveRows({ "Soft", "Hard" });
        CHECK(ReadFile(path) == written);

        saveRows({ "Hard", "Soft" });
        const std::string saved = ReadFile(path);
        CHECK(saved.find("Hard:") < saved.find("Soft:"));

        AssetManager::Open(file.Folder / "missing", "raw");
    }

    TEST_CASE("Set changes one row of a file, and the others stay with their order and unknown fields") {
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = file.Load(s_Tires + "  Soft: { Grp: 2 }\n  Hard: { Old: 1 }\n  Rain: { Laps: many }");
        table->Set("Hard", Shop::Tire { .Laps = 40 });
        table->Set("Snow", Shop::Tire {});
        CHECK(table->IsDirty());
        REQUIRE(AssetFile::Save(*table, file.Path));

        const Ref<DataTable> loaded = AssetFile::Load<DataTable>(file.Path);
        REQUIRE(loaded->GetRows().size() == 4);
        CHECK(loaded->GetRows()[0].ID == "Soft");
        CHECK(loaded->GetRows()[0].GetFields()["Grp"].as<int>() == 2);
        CHECK(loaded->GetRows()[1].ID == "Hard");
        CHECK(loaded->GetRows()[1].GetFields()["Laps"].as<int>() == 40);
        CHECK_FALSE(loaded->GetRows()[1].GetFields()["Old"]);
        CHECK(loaded->GetRows()[2].GetFields()["Laps"].as<std::string>() == "many");
        CHECK(loaded->GetRows()[3].ID == "Snow");
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A row whose own Save writes nothing has no fields, and one that writes a word isn't saved") {
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = CreateRef<DataTable>();
        table->Set("Penny", Shop::Coin {});
        table->Set("Pound", Shop::Coin { 100 });
        REQUIRE(AssetFile::Save(*table, file.Path));
        CHECK(AssetFile::Load<DataTable>(file.Path)->GetRows().size() == 2);
        CHECK(log.Errors.empty());

        table->Set("Debt", Shop::Coin { -5 });
        CHECK_FALSE(AssetFile::Save(*table, file.Path));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Debt is a row that its own Save doesn't write as a map of fields") != std::string::npos);
    }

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
        CheckMistake("Colour: 3\nRow: Shop.Tire\nRows:\n  Soft: {}", "line 6: Colour isn't known in a DataTable. Did you mean Renamed?", 1);

        CheckMistake(s_Tires + "  C3: {}\nRenamed: [Soft]", "line 9: Renamed must be a map from old IDs to new ones, such as { Soft: C3 }", 1);
        CheckMistake(s_Tires + "  C3: {}\nRenamed:\n  Soft:\n  Hard: C3", "line 10: Soft in Renamed needs its new ID behind it", 1);
        CheckMistake(s_Tires + "  C3: {}\nRenamed:\n  Soft: C3\n  Soft: C4", "line 11: Soft is there twice. The first one is used, in line 10", 1);
        CheckMistake(s_Tires + "  C3: {}\nRenamd: { Soft: C3 }", "line 9: Renamd isn't known in a DataTable. Did you mean Renamed?", 1);
    }

    TEST_CASE("The old IDs of rows are saved again") {
        TableFile file;
        ErrorLog log;
        const Ref<DataTable> table = file.Load(s_Tires + "  C3: {}\nRenamed: { Soft: C3, \"3\": C3 }");
        REQUIRE(table);
        REQUIRE(AssetFile::Save(*table, file.Path));

        const Ref<DataTable> again = AssetFile::Load<DataTable>(file.Path);
        REQUIRE(again);
        CHECK(again->GetNewIDsByOldID() == std::map<std::string, std::string> { { "3", "C3" }, { "Soft", "C3" } });
        CHECK(log.Errors.empty());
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

    TEST_CASE("A row of another type or without an ID isn't set") {
        ErrorLog log;
        DataTable table;
        table.SetCodeName("Tires");
        table.Set("Soft", Shop::Tire {});
        table.Set("Gold", Shop::Cup {});
        table.Set("", Shop::Tire {});
        CHECK(table.GetRows().size() == 1);
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("The rows of Tires are of the type Shop.Tire, so Gold of the type Shop.Cup can't be one") != std::string::npos);
        CHECK(log.Errors[1].find("A row of Tires needs an ID") != std::string::npos);

        TableFile file;
        file.Load(s_Tires)->Set("Gold", Shop::Cup {});
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[2].find("Tires.thebble are of the type Shop.Tire") != std::string::npos);
    }
}
