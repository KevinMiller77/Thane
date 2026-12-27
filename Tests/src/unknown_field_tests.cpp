#include <doctest/doctest.h>

#include <map>
#include <string>
#include <vector>

#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/Sprite.h>
#include <Core/ThaneCommon.h>
#include <Storage/FieldsYAML.h>
#include <Storage/Renames.h>
#include <Storage/Storage.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace Garage {
    Str( Shown );

    struct Tire {
        float Grip = 1.0f;
        int Laps = 0;
        int Wear = 0;

        Unsaved( Wear );
    };

    struct Car {
        std::string Label;
        Tire Front;
        std::vector<Tire> Spare;
        std::map<std::string, Tire> Rented;
    };

    struct Stand {
        Tire Shown;

        void Save(YAML::Node& data) const { data[Str::Shown] = SaveValue(Shown); }
        void Load(const YAML::Node& data) { LoadValue(data[Str::Shown], Shown); }
    };

    struct Empty {};

    struct Tool {
        int Size = 1;
    };

    class Wrench : public Tool {
        int m_Teeth = 0;

        Fields( Size, m_Teeth );
    };

    struct Badge {
        AssetRef<Sprite> Icon;
        Tire Back;
    };

    class Catalog : public Asset {
    public:
        static constexpr const char* TypeName = "Catalog";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override { data[Str::Shown] = SaveValue(Shown); }

        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            ReportUnknownFieldsScope scope;
            LoadedFieldScope place(TypeName, Str::Shown);
            LoadValue(data[Str::Shown], Shown);
            return true;
        }

        Tire Shown;
    };

    struct Shelf {
        AssetRef<Catalog> Offers;
        Tire Back;
    };

    struct Wall {
        std::vector<Collider2D> Parts;
        CollisionShape2D Hole;
    };

    struct Clerk {
        Tire Mine;

        void Save(YAML::Node& data) const {}

        void Load(const YAML::Node& data) {
            Storage::Get(Lifetime::Run).GetPart<Tire>();
            LoadValue(data, Mine);
        }
    };
}

namespace {
    Str( Parts );
    Str( Grp   );

    using Errors = std::vector<std::string>;

    template<typename T>
    Errors LoadReported(const std::string& text, T& value) {
        ErrorLog errors;
        ReportUnknownFieldsScope scope;
        LoadValue(YAML::Load(text), value);
        for (std::string& error : errors.Errors)
            error.erase(0, error.find("[Storage]"));

        return errors.Errors;
    }

    template<typename T>
    Errors LoadReported(const std::string& text) {
        T value;
        return LoadReported(text, value);
    }

    struct Project {
        Project() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        std::string SaveWithTypo(const Ref<Asset>& asset, const std::string& field, const std::string& typo) {
            REQUIRE(AssetManager::Save(asset, "Linked.thebble"));

            std::string text;
            std::filesystem::path file = Folder / "assets/Linked.thebble";
            REQUIRE(LoadFile(file, text));
            text.replace(text.find(field), field.size(), typo);
            REQUIRE(SaveFile(file, text));
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));

            return asset->GetID().ToString();
        }

        TempFolder Folder;
    };
}

TEST_SUITE("Unknown fields") {
    TEST_CASE("Each one is named with the closest field and its line, and the others are loaded") {
        Garage::Tire tire;
        CHECK(LoadReported("Laps: 12\nGrp: 2\nLabs: 3", tire) == Errors {
            "[Storage] Garage::Tire has no field \"Grp\" (line 2). Did you mean Grip?\n",
            "[Storage] Garage::Tire has no field \"Labs\" (line 3). Did you mean Laps?\n"
        });
        CHECK(tire.Laps == 12);
        CHECK(tire.Grip == 1.0f);
    }

    TEST_CASE("Also in structs in structs, lists, maps and a type with its own Load") {
        CHECK(LoadReported<Garage::Car>("{ Label: Red, Front: { Grp: 2 }, Spare: [{ Laps: 1 }, { Labs: 3 }], Rented: { Ann: { Gripp: 1 } } }") == Errors {
            "[Storage] Garage::Car.Front has no field \"Grp\" (line 1). Did you mean Grip?\n",
            "[Storage] Garage::Car.Spare has no field \"Labs\" (line 1). Did you mean Laps?\n",
            "[Storage] Garage::Car.Rented has no field \"Gripp\" (line 1). Did you mean Grip?\n"
        });
        CHECK(LoadReported<Garage::Stand>("{ Shown: { Grp: 2 } }") == Errors { "[Storage] Garage::Tire has no field \"Grp\" (line 1). Did you mean Grip?\n" });
    }

    TEST_CASE("The names are those in the file, also of a private field and of a base") {
        CHECK(LoadReported<Garage::Wrench>("{ Size: 3, Teeth: 4 }").empty());
        CHECK(LoadReported<Garage::Wrench>("{ m_Teeth: 4 }") == Errors { "[Storage] Garage::Wrench has no field \"m_Teeth\" (line 1). Did you mean Teeth?\n" });
    }

    TEST_CASE("Colliders and shapes name theirs too") {
        std::string box = "Type: Circle, Points: [[0, 0]], Radius: 1";
        CHECK(LoadReported<Garage::Wall>("{ Parts: [{ Name: Door, Tag: Solid, Enabeld: false, " + box + " }], Hole: { Radios: 2, " + box + " } }") == Errors {
            "[Storage] Garage::Wall.Parts has no field \"Enabeld\" (line 1). Did you mean Enabled?\n",
            "[Storage] Garage::Wall.Hole has no field \"Radios\" (line 1). Did you mean Radius?\n"
        });
    }

    TEST_CASE("An asset that a field links to is another file, so nothing in it is named") {
        AssetTypes::Register<Sprite>();
        Project project;
        Ref<Sprite> sprite = CreateRef<Sprite>();
        sprite->SetBorder({ .Left = 2 });
        const std::string id = project.SaveWithTypo(sprite, "Left", "Lfet");

        Garage::Badge badge;
        CHECK(LoadReported("{ Icon: " + id + ", Back: { Grp: 1 } }", badge) == Errors {
            "[Storage] Garage::Badge.Back has no field \"Grp\" (line 1). Did you mean Grip?\n"
        });
        CHECK(badge.Icon.Get()->GetID() == sprite->GetID());
    }

    TEST_CASE("A linked asset that checks its own fields gives its own place, not that of the link") {
        AssetTypes::Register<Garage::Catalog>();
        Project project;
        const std::string id = project.SaveWithTypo(CreateRef<Garage::Catalog>(), "Grip", "Grp");

        const Errors errors = LoadReported<Garage::Shelf>("{ Offers: " + id + ", Back: { Labs: 1 } }");
        REQUIRE(errors.size() == 2);
        CHECK(errors[0].find("[Storage] Catalog.Shown has no field \"Grp\" (line ") == 0);
        CHECK(errors[1] == "[Storage] Garage::Shelf.Back has no field \"Labs\" (line 1). Did you mean Laps?\n");
    }

    TEST_CASE("A list has no fields, so nothing is said about them") {
        ReportUnknownFieldsScope scope;
        ErrorLog errors;
        CHECK_NOTHROW(ReportUnknownFields(YAML::Load("[1, 2]"), "Shape", { Str::Parts }, {}));
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("Data of a save that waited until then isn't named either") {
        Storage::Get(Lifetime::Run).GetPart<Garage::Tire>().Laps = 5;
        YAML::Node saved = Storage::Get(Lifetime::Run).Save();
        saved[Str::Parts].begin()->second[Str::Grp] = 2;
        Storage::Shutdown();
        REQUIRE(Storage::Get(Lifetime::Run).Load(saved));

        CHECK(LoadReported<Garage::Clerk>("{ Labs: 1 }") == Errors { "[Storage] Garage::Tire has no field \"Labs\" (line 1). Did you mean Laps?\n" });
        CHECK(Storage::Get(Lifetime::Run).GetPart<Garage::Tire>().Laps == 5);
        Storage::Shutdown();
    }

    TEST_CASE("One scope inside another doesn't end it") {
        ReportUnknownFieldsScope outer;
        CHECK(LoadReported<Garage::Tire>("{ Grp: 2 }").size() == 1);

        ErrorLog errors;
        Garage::Tire tire;
        LoadValue(YAML::Load("{ Grp: 2 }"), tire);
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("Whoever loads the file can say where it is") {
        LoadedFieldScope row("Tires", "Soft");
        CHECK(LoadReported<Garage::Tire>("{ Grp: 2 }") == Errors { "[Storage] Tires.Soft has no field \"Grp\" (line 1). Did you mean Grip?\n" });
    }

    TEST_CASE("A field that isn't saved is unknown too, and a struct without fields has no closest one") {
        CHECK(LoadReported<Garage::Tire>("{ Wear: 2 }").size() == 1);
        CHECK(LoadReported<Garage::Empty>("{ Grip: 2 }") == Errors { "[Storage] Garage::Empty has no field \"Grip\" (line 1)\n" });
    }

    TEST_CASE("The old name of a field is fine") {
        RenamedField<Garage::Tire>("Rounds", "Laps");
        Garage::Tire tire;
        CHECK(LoadReported("{ Rounds: 7 }", tire).empty());
        CHECK(tire.Laps == 7);
    }

    TEST_CASE("Without it nothing is said, as in a player's save, also right after a file that broke") {
        ErrorLog errors;
        Garage::Tire tire;
        CHECK_THROWS(LoadReported("{ Laps: many }", tire));

        LoadValue(YAML::Load("{ Grp: 2, Laps: 4 }"), tire);
        CHECK(tire.Laps == 4);
        CHECK(errors.Errors.empty());
    }
}
