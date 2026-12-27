#include <doctest/doctest.h>

#include <string>

#include <yaml-cpp/yaml.h>

#include <Storage/FieldsYAML.h>
#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace Derby {
    struct Car;

    struct Tire {
        float Grip = 1.0f;
        RowRef<Car> MadeFor;
        RowRef<Tire> Spare;
    };

    struct Car {
        int Doors = 4;
        RowRef<Tire> Tires = "Soft";
    };

    struct CarSetup {
        RowRef<Tire> Tires = "Soft";
        RowRef<Car> Rival;
    };
}

namespace {
    struct Project {
        TempFolder Folder;

        explicit Project(const std::string& tires, const std::string& cars = "") {
            AssetTypes::RegisterEngineTypes();
            Write("Tires", "Derby.Tire", tires);
            Write("Cars", "Derby.Car", cars);
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Write(const std::string& name, const std::string& type, const std::string& data) {
            const std::string header = "Thebble: 1\nType: DataTable\nId: " + Thane::GUID::Generate().ToString() + "\nTypeVersion: 1\nData:\n";
            REQUIRE(SaveFile(Folder / ("assets/" + name + ".thebble"), header + "  Row: " + type + "\n  Rows:\n" + data));
        }
    };

    Derby::CarSetup LoadSetup(const std::string& saved) {
        Derby::CarSetup setup;
        LoadValue(YAML::Load(saved), setup);
        return setup;
    }

    void CheckOnly(const ErrorLog& log, const std::string& expected) {
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("RowRef") {
    TEST_CASE("A link finds its row, and is saved as the ID") {
        Project project("    Soft: { Grip: 1.5 }\n    Hard: { Grip: 0.5 }\n");
        ErrorLog log;
        const Derby::CarSetup usual;
        CHECK(usual.Tires->Grip == 1.5f);

        const Derby::CarSetup setup = LoadSetup("{ Tires: Hard }");
        CHECK(setup.Tires->Grip == 0.5f);
        CHECK(&*setup.Tires == &Tables::Get<Derby::Tire>("Hard"));
        CHECK(setup.Tires.GetID() == "Hard");
        CHECK(setup.Tires == "Hard");
        CHECK_FALSE(setup.Tires == usual.Tires);

        const std::string saved = YAML::Dump(SaveValue(setup));
        CHECK(saved == "Tires: Hard\nRival: \"\"");
        CHECK(LoadSetup(saved).Tires == setup.Tires);
        CHECK(LoadSetup(saved).Rival.IsEmpty());
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Rows can link to rows, also to each other and to their own type") {
        Project project("    Soft: { MadeFor: Kart, Spare: Hard }\n    Hard: { Grip: 0.5, MadeFor: Kart }\n", "    Kart: { Doors: 0, Tires: Hard }\n");
        ErrorLog log;
        const Derby::Tire& soft = Tables::Get<Derby::Tire>("Soft");
        CHECK(soft.MadeFor->Doors == 0);
        CHECK(soft.MadeFor->Tires->Grip == 0.5f);
        CHECK(soft.Spare->MadeFor->Tires == soft.Spare);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("An ID that isn't there is an error when it is loaded, and stays for the next save") {
        Project project("    Soft: { Grip: 1.5, Spare: Hrad }\n    Hard: {}\n");
        ErrorLog log;
        const Derby::CarSetup setup = LoadSetup("{ Tires: Sfot }");
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Tires.thebble.Soft.Spare: No Derby.Tire has the ID \"Hrad\" (line 8). Did you mean Hard?") != std::string::npos);
        CHECK(log.Errors[1].find("Derby::CarSetup.Tires: No Derby.Tire has the ID \"Sfot\" (line 1). Did you mean Soft?") != std::string::npos);

        CHECK(setup.Tires->Grip == 1.0f);
        CHECK(log.Errors.size() == 2);
        CHECK(YAML::Dump(SaveValue(setup)).find("Tires: Sfot") != std::string::npos);
    }

    TEST_CASE("An empty link is fine until it is used, then it is one error and has the defaults") {
        Project project("    Soft: { Grip: 1.5 }\n");
        ErrorLog log;
        for (const char* saved : { "{ Tires: }", "{ Tires: \"\" }" }) {
            const Derby::CarSetup setup = LoadSetup(saved);
            CHECK(setup.Tires.IsEmpty());
            CHECK(log.Errors.empty());
        }

        const RowRef<Derby::Tire> empty;
        for (int i = 0; i < 2; i++)
            CHECK(empty->Grip == 1.0f);
        CheckOnly(log, "A Derby.Tire was asked for with an empty ID, so it has the defaults");
    }

    TEST_CASE("A link by an old ID gets the new one, and saves it") {
        Project project("    C3: { Grip: 1.5 }\n  Renamed: { Soft: C3 }\n");
        ErrorLog log;
        const Derby::CarSetup setup = LoadSetup("{ Tires: Soft }");
        CHECK(setup.Tires == "C3");
        CHECK(setup.Tires->Grip == 1.5f);

        const RowRef<Derby::Tire> old = "Soft";
        CHECK_FALSE(setup.Tires == old);
        CHECK(&*setup.Tires == &*old);

        CHECK(Derby::CarSetup().Tires->Grip == 1.5f);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Something else than an ID is an error with its line") {
        Project project("    Soft: { Grip: 1.5, Spare: [Hard] }\n");
        ErrorLog log;
        CHECK(Tables::Get<Derby::Tire>("Soft").Spare.IsEmpty());
        CheckOnly(log, "Tires.thebble.Soft.Spare can't be read (line 8), so it keeps its usual value: a link to a row is its ID, a word");
        CHECK_THROWS(LoadSetup("{ Tires: { Soft: 1 } }"));
    }
}
