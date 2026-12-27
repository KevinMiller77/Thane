#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

struct StorageHome {
    int Rooms = 4;
};

namespace Kart {
    Str( Rival  );
    Str( Nobody );

    enum class Surface { Dry, Wet };

    struct Wear {
        float PerLap = 0.1f;
        int Limit = 9;
    };

    struct Tire {
        Text Name;
        float Grip = 1.0f;
        int Laps = 20;
        Surface For = Surface::Dry;
        Wear Loss;
        AssetRef<Sprite> Icon;
    };

    struct Track {
        int Laps = 3;
    };

    struct Driver {
        Scope<int> Loan;
        int Age = 20;

        Unsaved( Loan );
    };

    struct Racer {
        std::string Rival;
        bool IsRivalKnown = false;

        void Save(YAML::Node& data) const { data[Str::Rival] = Rival; }

        void Load(const YAML::Node& data) {
            Rival = data[Str::Rival].as<std::string>();
            if (Rival == Str::Nobody)
                throw std::runtime_error(Str::Nobody);

            IsRivalKnown = Tables::Exists<Racer>(Rival);
        }
    };

    struct Echo {
        int Volume = 0;

        Echo();
        Fields( Volume );
    };

    static bool s_EchoAsks = true;

    Echo::Echo() {
        if (s_EchoAsks)
            Volume = Tables::Get<Echo>("Loud").Volume;
    }

    struct Valley {
        std::vector<Echo> Echoes;
        int Depth = 5;
    };

    class Level : public Asset {
    public:
        static constexpr const char* TypeName = "KartLevel";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override {}

        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            Laps = Tables::Get<Tire>("Soft").Laps;
            return true;
        }

        int Laps = 0;
    };
}

namespace {
    const std::string s_TireRows = "  Row: Kart.Tire\n  Rows:\n";

    struct Project {
        TempFolder Folder;

        Project() { AssetTypes::RegisterEngineTypes(); }
        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Write(const std::string& path, const std::string& data, const std::string& type = "DataTable") {
            const std::string header = "Thebble: 1\nType: " + type + "\nId: " + Thane::GUID::Generate().ToString() + "\nTypeVersion: 1\nData:\n";
            REQUIRE(SaveFile(Folder / ("assets/" + path), header + data));
        }

        void Open() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
    };

    void CheckOnly(const ErrorLog& log, const std::string& expected) {
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("Tables") {
    TEST_CASE("A row has what the file says, and the struct's defaults for the rest") {
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    Soft: { Name: Softy, Grip: 1.5, For: Wet, Loss: { Limit: 4 } }\n    Hard: {}\n");
        project.Open();

        ErrorLog log;
        const Kart::Tire& soft = Tables::Get<Kart::Tire>("Soft");
        CHECK(soft.Name == "Softy");
        CHECK(soft.Grip == 1.5f);
        CHECK(soft.Laps == 20);
        CHECK(soft.For == Kart::Surface::Wet);
        CHECK(soft.Loss.Limit == 4);
        CHECK(soft.Loss.PerLap == 0.1f);
        CHECK(Tables::Get<Kart::Tire>("Hard").Grip == 1.0f);

        CHECK(&soft == &Tables::Get<Kart::Tire>("Soft"));
        CHECK(Tables::Exists<Kart::Tire>("Hard"));
        CHECK_FALSE(Tables::Exists<Kart::Tire>("hard"));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Several tables count as one, by path and then in the order of the file") {
        Project project;
        project.Write("b/More.thebble", s_TireRows + "    Rain: {}\n    Soft: { Laps: 2 }\n");
        project.Write("a/Tires.thebble", s_TireRows + "    Soft: { Laps: 1 }\n    Hard: {}\n");
        project.Write("Tracks.thebble", "  Row: Kart.Track\n  Rows: { Soft: {} }\n");
        project.Open();

        ErrorLog log;
        std::string ids;
        for (const auto& [id, tire] : Tables::GetAll<Kart::Tire>())
            ids += id + " ";

        CHECK(ids == "Soft Hard Rain ");
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 1);
        CHECK(Tables::Get<Kart::Track>("Soft").Laps == 3);
        CheckOnly(log, "Soft is in a/Tires.thebble and again in b/More.thebble. The first one is used");
    }

    TEST_CASE("An unknown ID is one error with the closest one, and has the defaults") {
        for (const std::string& id : { "Sofd", "SOFT", "soft" }) {
            Project project;
            project.Write("Tires.thebble", s_TireRows + "    Slot: {}\n    Soft: { Laps: 1 }\n");
            project.Open();

            ErrorLog log;
            CHECK(Tables::Get<Kart::Tire>(id).Laps == 20);
            CHECK(Tables::Get<Kart::Tire>(id).Laps == 20);
            CheckOnly(log, "No Kart.Tire has the ID \"" + id + "\". Did you mean Soft?");
        }
    }

    TEST_CASE("A row is also found by the IDs it had before, and it is there once") {
        Project project;
        project.Write("a.thebble", s_TireRows + "    C3: { Laps: 3 }\n    Hard: { Laps: 40 }\n  Renamed: { Soft: C4, C4: C3 }\n");
        project.Write("b.thebble", s_TireRows + "    Rain: { Laps: 7 }\n  Renamed: { Wet: Rain, Slick: Hard }\n");
        project.Open();

        ErrorLog log;
        for (const char* id : { "C3", "C4", "Soft" })
            CHECK(Tables::Get<Kart::Tire>(id).Laps == 3);

        CHECK(Tables::Get<Kart::Tire>("Wet").Laps == 7);
        CHECK(Tables::Get<Kart::Tire>("Slick").Laps == 40);
        CHECK(Tables::Exists<Kart::Tire>("Soft"));
        CHECK(Tables::GetAll<Kart::Tire>().size() == 3);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Two tables that rename one ID to different rows are an error, and the first one counts") {
        Project project;
        project.Write("a.thebble", s_TireRows + "    C3: { Laps: 3 }\n  Renamed: { Soft: C3, Hard: C3 }\n");
        project.Write("b.thebble", s_TireRows + "    C4: { Laps: 4 }\n  Renamed: { Soft: C4, Hard: Medium, Medium: C3 }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 3);
        CHECK(Tables::Get<Kart::Tire>("Hard").Laps == 3);
        CheckOnly(log, "The Kart.Tire Soft is renamed to C3 in one table and to C4 in another. The first one is used");
    }

    TEST_CASE("A new ID that no row has, a circle, and an old ID that a row still has are errors") {
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    Soft: { Laps: 1 }\n    Hard: { Laps: 40 }\n  Renamed: { Old: Hrad, A: B, B: A, Soft: Hard }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 1);
        CHECK_FALSE(Tables::Exists<Kart::Tire>("Old"));
        CHECK_FALSE(Tables::Exists<Kart::Tire>("A"));
        REQUIRE(log.Errors.size() == 4);
        CHECK(log.Errors[0].find("The Kart.Tire A is renamed to B, but no row has that ID") != std::string::npos);
        CHECK(log.Errors[2].find("The Kart.Tire Old is renamed to Hrad, but no row has that ID. Did you mean Hard?") != std::string::npos);
        CHECK(log.Errors[3].find("The Kart.Tire Soft is renamed to Hard, but a row still has the old ID. That row is used") != std::string::npos);
    }

    TEST_CASE("A type without a table is one error with the closest one") {
        Project project;
        project.Write("Tires.thebble", "  Row: Kart::Tire\n  Rows: { Soft: {} }\n");
        project.Write("Tracks.thebble", "  Row: Kart.Track\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::GetAll<Kart::Track>().empty());
        CHECK(log.Errors.empty());

        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 20);
        CHECK_FALSE(Tables::Exists<Kart::Tire>("Soft"));
        CHECK(Tables::GetAll<Kart::Tire>().empty());
        CheckOnly(log, "No data table has rows of the type Kart.Tire. Did you mean Kart::Tire?");
    }

    TEST_CASE("A mistake in a field names the table, the row and the field, and the others are right") {
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    Soft: { Grp: 2, Laps: many, Loss: { Limit: x, PerLap: 0.5 }, For: Wett, Grip: 1.5 }\n    Hard: { Laps: 40 }\n");
        project.Open();

        ErrorLog log;
        const Kart::Tire& soft = Tables::Get<Kart::Tire>("Soft");
        CHECK(soft.Grip == 1.5f);
        CHECK(soft.Laps == 20);
        CHECK(soft.Loss.Limit == 9);
        CHECK(soft.Loss.PerLap == 0.5f);
        CHECK(Tables::Get<Kart::Tire>("Hard").Laps == 40);

        REQUIRE(log.Errors.size() == 4);
        CHECK(log.Errors[0].find("Tires.thebble.Soft has no field \"Grp\" (line 8). Did you mean Grip?") != std::string::npos);
        CHECK(log.Errors[1].find("Tires.thebble.Soft.Laps can't be read (line 8), so it keeps its usual value") != std::string::npos);
        CHECK(log.Errors[2].find("Tires.thebble.Soft.For: Kart::Surface has no value \"Wett\"") != std::string::npos);
        CHECK(log.Errors[3].find("Tires.thebble.Soft.Loss.Limit can't be read (line 8)") != std::string::npos);
    }

    TEST_CASE("A broken file costs only its own rows") {
        Project project;
        project.Write("Broken.thebble", s_TireRows + "    - Soft\n");
        project.Write("Tires.thebble", s_TireRows + "    Soft: { Laps: 1 }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 1);
        CheckOnly(log, "Rows must be a map");
    }

    TEST_CASE("If the only table of a type can't be read, the error names that file and no other type") {
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    - Soft\n");
        project.Write("Tracks.thebble", "  Row: Kart.Track\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::GetAll<Kart::Tire>().empty());
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[1].find("No data table has rows of the type Kart.Tire. Tires.thebble couldn't be read\n") != std::string::npos);
    }

    TEST_CASE("A link that is no ID is named like every wrong value, and the others are right") {
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    Soft: { Icon: tree, Laps: 5 }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 5);
        CheckOnly(log, "Tires.thebble.Soft.Icon can't be read (line 8), so it keeps its usual value: tree is no ID of a Sprite");
    }

    TEST_CASE("Another project has its own rows, also of a type that was unknown") {
        Project first, second;
        first.Write("Tires.thebble", s_TireRows + "    Soft: { Laps: 1 }\n");
        second.Write("Tires.thebble", s_TireRows + "    Soft: { Laps: 2 }\n");
        second.Write("Tracks.thebble", "  Row: Kart.Track\n  Rows: { Lake: { Laps: 7 } }\n");

        first.Open();
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 1);
        CHECK_FALSE(Tables::Exists<Kart::Track>("Lake"));

        second.Open();
        CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 2);
        CHECK(Tables::Get<Kart::Track>("Lake").Laps == 7);
    }

    TEST_CASE("The name of a struct of the engine has no namespace") {
        Project project;
        project.Write("Homes.thebble", "  Row: StorageHome\n  Rows: { Lever: { Lifetime: Run } }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Thane::StorageHome>("Lever").Lifetime == Lifetime::Run);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A struct of the game with the same name is one error that names both") {
        Project project;
        project.Write("Homes.thebble", "  Row: StorageHome\n  Rows: { Lever: { Lifetime: Run } }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Thane::StorageHome>("Lever").Lifetime == Lifetime::Run);
        for (int i = 0; i < 2; i++)
            CHECK(Tables::Get<::StorageHome>("Lever").Rooms == 4);

        CheckOnly(log, "The structs Thane.StorageHome and StorageHome are both StorageHome in a table");
    }

    TEST_CASE("Looking for a type that no file names doesn't load the tables") {
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    - Soft\n");
        project.Open();

        ErrorLog log;
        CHECK_FALSE(Tables::HasRowsOf("KnownVariable"));
        CHECK(log.Errors.empty());

        CHECK_FALSE(Tables::HasRowsOf("Kart.Tire"));
        CheckOnly(log, "Rows must be a map");
    }

    TEST_CASE("A row can have a field that can't be copied") {
        Project project;
        project.Write("Drivers.thebble", "  Row: Kart.Driver\n  Rows: { Ada: { Age: 30 } }\n");
        project.Open();

        CHECK(Tables::Get<Kart::Driver>("Ada").Age == 30);
    }

    TEST_CASE("All rows are there before the first one is loaded, and one whose own Load fails has its defaults") {
        Project project;
        project.Write("Racers.thebble", "  Row: Kart.Racer\n  Rows:\n    Ada: { Rival: Bob }\n    Eve: { Rival: Nobody }\n    Bob: { Rival: Eva }\n");
        project.Open();

        ErrorLog log;
        CHECK(Tables::Get<Kart::Racer>("Ada").IsRivalKnown);
        CHECK_FALSE(Tables::Get<Kart::Racer>("Bob").IsRivalKnown);
        CHECK(Tables::Get<Kart::Racer>("Eve").Rival.empty());
        CheckOnly(log, "Racers.thebble.Eve can't be read (line 9), so it keeps its usual value: Nobody");
    }

    TEST_CASE("A link to a missing asset is named with its table, row and field, also while another file is read") {
        const std::string id = Thane::GUID::Generate().ToString();
        Project project;
        project.Write("Tires.thebble", s_TireRows + "    Soft: { Icon: " + id + ", Laps: 5 }\n");
        AssetTypes::Register<Kart::Level>();
        project.Write("Level.thebble", "  {}\n", Kart::Level::TypeName);
        project.Open();

        ErrorLog log;
        LoadedFieldScope otherPlace("Scene", "Tire");
        const Ref<Kart::Level> level = std::dynamic_pointer_cast<Kart::Level>(AssetManager::Load(AssetManager::GetAll()[0]));
        REQUIRE(level);
        CHECK(level->Laps == 5);
        CheckOnly(log, "No Sprite has the ID " + id + ", needed by Tires.thebble.Soft.Icon\n");
    }

    TEST_CASE("A row whose constructor asks for its own type is an error and no endless loop") {
        Project project;
        project.Write("Echoes.thebble", "  Row: Kart.Echo\n  Rows: { Loud: { Volume: 3 } }\n");
        project.Write("Again.thebble", "  Row: Kart.Echo\n  Rows: { Loud: { Volume: 4 } }\n");
        project.Open();

        Kart::s_EchoAsks = true;
        ErrorLog log;
        CHECK_THROWS_AS(Tables::Get<Kart::Echo>("Loud"), std::logic_error);
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Loud is in Again.thebble and again in Echoes.thebble") != std::string::npos);
        CHECK(log.Errors[1].find("A Kart.Echo asks for a row of its own type while it is made") != std::string::npos);

        Kart::s_EchoAsks = false;
        CHECK(Tables::Get<Kart::Echo>("Loud").Volume == 4);
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("If a type inside a row does that, the row has its defaults, and the others are right") {
        Project project;
        project.Write("Valleys.thebble", "  Row: Kart.Valley\n  Rows:\n    Deep: { Depth: 9, Echoes: [{}] }\n    Flat: { Depth: 1 }\n");
        project.Open();

        Kart::s_EchoAsks = true;
        ErrorLog log;
        CHECK(Tables::Get<Kart::Valley>("Deep").Depth == 5);
        CHECK(Tables::Get<Kart::Valley>("Flat").Depth == 1);
        Kart::s_EchoAsks = false;

        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[2].find("Valleys.thebble.Deep can't be read (line 8), so it keeps its usual value: Kart.Echo asks for a row of its own type") != std::string::npos);
    }

    TEST_CASE("Code can save a table again after somebody asked for its rows") {
        Project project;
        std::filesystem::create_directories(project.Folder / "assets");
        project.Open();

        ErrorLog log;
        for (int laps : { 5, 6 }) {
            const Ref<DataTable> table = CreateRef<DataTable>();
            table->Set("Soft", Kart::Tire { .Laps = laps });
            CHECK(AssetManager::Save(table, "Tires.thebble"));
            CHECK(Tables::Get<Kart::Tire>("Soft").Laps == 5);
        }
        CHECK(log.Errors.empty());
    }
}
