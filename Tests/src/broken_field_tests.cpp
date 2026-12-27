#include <doctest/doctest.h>

#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Asset/AssetRef.h>
#include <Asset/Sprite.h>
#include <Core/Ref.h>
#include <Storage/FieldsYAML.h>
#include <Text/Text.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace Dealer {
    enum class Fuel { Petrol, Electric };

    struct Engine {
        int Power = 90;
        float Volume = 1.6f;
    };

    struct Car {
        Text Name = "Car";
        int Seats = 4;
        bool IsNew = true;
        Fuel Uses = Fuel::Electric;

        Engine Front;
        std::vector<int> Gears = { 1, 2 };
        std::map<std::string, Engine> Others;
        AssetRef<Sprite> Icon;
    };

    struct Slot {
        Scope<int> Loan;
        int Price = 7;

        Unsaved( Loan );
    };

    struct Shelf {
        std::vector<Slot> Slots;
    };

    class Safe {
    public:
        ~Safe() {}

        int GetPrice() const { return m_Slots.empty() ? 0 : m_Slots[0].Price; }

        void Save(YAML::Node& data) const { data = SaveValue(m_Slots); }
        void Load(const YAML::Node& data) { LoadValue(data, m_Slots); }

    private:
        std::vector<Slot> m_Slots;
    };

    struct Drawers : std::vector<Slot> {
        ~Drawers() {}
    };

    struct Store {
        std::vector<Slot> List;
        std::map<std::string, Slot> Map;
        std::vector<Shelf> Shelves;
        std::array<Slot, 2> Pair;
        Slot Single;
        Shelf Inner;
        Safe Locked;
        std::array<Safe, 1> Vault;
        Drawers Desk;
        int Last = 1;
    };

    struct Plate {
        std::string Letters = "AB";
        int Number = 12;

        void Save(YAML::Node& data) const {
            if (*this != Plate())
                data = Letters + " " + std::to_string(Number);
        }

        void Load(const YAML::Node& data) {
            Letters = data.as<std::string>().substr(0, 2);
            Number = std::stoi(data.as<std::string>().substr(3));
        }

        bool operator==(const Plate& other) const = default;
    };

    struct Van {
        Plate Usual;
        Plate Own { "CD", 34 };
        std::pair<int, std::string> Size { 3, "big" };
        std::vector<Engine> Engines { { 50, 1.0f } };
    };

    struct Tire {
        float Grip = 1.0f;
    };
}

namespace {
    template<typename T>
    void LoadSkipping(const std::string& text, T& value) {
        SkipBrokenFieldsScope scope;
        LoadValue(YAML::Load(text), value);
    }

    Dealer::Car LoadCar(const std::string& text) {
        Dealer::Car car;
        LoadSkipping(text, car);
        return car;
    }

    void CheckError(const std::string& text, const std::string& expected) {
        CAPTURE(text);
        ErrorLog log;
        LoadCar(text);
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("Broken fields") {
    TEST_CASE("One keeps its usual value, and the others are loaded") {
        ErrorLog log;
        const Dealer::Car car = LoadCar("Name: Bus\nSeats: many\nIsNew: false\nGears: [5, x]\nFront: { Power: [1], Volume: 2.5 }\nOthers: { Rear: { Power: 40, Volume: big } }");
        CHECK(car.Name == "Bus");
        CHECK(car.Seats == 4);
        CHECK_FALSE(car.IsNew);
        CHECK(car.Gears == std::vector { 1, 2 });
        CHECK(car.Front.Power == 90);
        CHECK(car.Front.Volume == 2.5f);
        CHECK(car.Others.at("Rear").Power == 40);
        CHECK(car.Others.at("Rear").Volume == 1.6f);
        CHECK(log.Errors.size() == 4);
    }

    TEST_CASE("The error has the place and the line") {
        CheckError("Name: Bus\nSeats: many", "[Storage] Dealer::Car.Seats can't be read (line 2), so it keeps its usual value");
        CheckError("Name: Bus\nSeats:", "Dealer::Car.Seats can't be read (line 2)");
        CheckError("Name: [Bus]", "a text is its words, or { ID: ... }");
        CheckError("Name: Bus\nFront: 3", "Dealer::Car.Front can't be read (line 2)");
        CheckError("Name: Bus\nFront: { Power: x }", "Dealer::Car.Front.Power can't be read (line 2)");
        CheckError("Icon: [1]", "Dealer::Car.Icon can't be read");
        CheckError("Icon: tree", "Dealer::Car.Icon can't be read (line 1), so it keeps its usual value: tree is no ID of a Sprite");
    }

    TEST_CASE("An unknown value of an enum is an error too, and only a warning without the scope") {
        CheckError("Name: Bus\nUses: Petrool", "Dealer::Car.Uses: Dealer::Fuel has no value \"Petrool\", so it is left out (line 2)");

        ErrorLog errors;
        WarningLog warnings;
        Dealer::Car car;
        LoadValue(YAML::Load("Uses: Petrool"), car);
        CHECK(errors.Errors.empty());
        CHECK(warnings.Warnings.size() == 1);
    }

    TEST_CASE("Without the scope, and in another file, a broken field still stops everything") {
        Dealer::Car car;
        CHECK_THROWS_AS(LoadValue(YAML::Load("Seats: many"), car), YAML::Exception);

        SkipBrokenFieldsScope scope;
        {
            OtherFileScope other;
            CHECK_THROWS_AS(LoadValue(YAML::Load("Seats: many"), car), YAML::Exception);
        }
        CHECK_NOTHROW(LoadValue(YAML::Load("Seats: many"), car));
    }

    TEST_CASE("A field that is there twice is an error where unknown ones are, and the first one is used") {
        ErrorLog log;
        ReportUnknownFieldsScope scope;
        Dealer::Car car;
        LoadValue(YAML::Load("Seats: 2\nName: Bus\nSeats: 5"), car);
        CHECK(car.Seats == 2);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Dealer::Car has \"Seats\" twice (line 3). Only the first one is read") != std::string::npos);
    }

    TEST_CASE("A key that is twice in a map is one too, and without the check the last one counts as before") {
        const YAML::Node saved = YAML::Load("Others:\n  Rear: { Power: 1 }\n  Rear: { Power: 2 }");
        Dealer::Car car;
        ErrorLog log;
        LoadValue(saved, car);
        CHECK(car.Others.at("Rear").Power == 2);
        CHECK(log.Errors.empty());

        ReportUnknownFieldsScope scope;
        LoadValue(saved, car);
        CHECK(car.Others.at("Rear").Power == 1);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Dealer::Car.Others has \"Rear\" twice (line 3). Only the first one is read") != std::string::npos);
    }

    TEST_CASE("Two spellings of one key in a map are one that is twice") {
        ErrorLog log;
        ReportUnknownFieldsScope scope;
        std::map<int, int> laps;
        LoadValue(YAML::Load("7: 1\n+7: 2\n8: 3"), laps);
        CHECK(laps == std::map<int, int> { { 7, 1 }, { 8, 3 } });
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("has \"+7\" twice (line 2). Only the first one is read") != std::string::npos);
    }

    TEST_CASE("The old name of a field beside the new one is an error where unknown fields are") {
        RenamedField<Dealer::Tire>("Hold", "Grip");
        ErrorLog log;
        ReportUnknownFieldsScope scope;
        Dealer::Tire tire;
        LoadValue(YAML::Load("Hold: 2\nGrip: 3"), tire);
        CHECK(tire.Grip == 2.0f);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Dealer::Tire has \"Hold\" and \"Grip\", two names of one field (line 2). Only Hold is read") != std::string::npos);

        RenamedField<Dealer::Tire>("Bite", "Grip");
        LoadValue(YAML::Load("Hold: 2\nBite: 3"), tire);
        CHECK(tire.Grip == 3.0f);
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[1].find("\"Hold\" and \"Bite\", two names of one field (line 2). Only Bite is read") != std::string::npos);
    }

    TEST_CASE("Things that can't be copied are loaded wherever they are, and a broken one costs only its field") {
        Dealer::Store store;
        const std::string right = "List: [{ Price: 1 }], Map: { A: { Price: 2 } }, Shelves: [{ Slots: [{ Price: 3 }] }], Pair: [{ Price: 4 }], Locked: [{ Price: 5 }], Vault: [[{ Price: 6 }]], Desk: [{ Price: 7 }]";
        LoadValue(YAML::Load("{ " + right + " }"), store);
        CHECK(store.Shelves[0].Slots[0].Price == 3);

        ErrorLog log;
        LoadSkipping("{ " + right + " }", store);
        CHECK(log.Errors.empty());

        LoadSkipping("{ List: [{}, 3], Map: { B: 3 }, Shelves: [3], Pair: [{ Price: 8 }, 3], Single: 3, Inner: 3, Locked: [3], Vault: [[3]], Desk: [3], Last: 2 }", store);
        CHECK(log.Errors.size() == 9);
        CHECK(store.List[0].Price == 1);
        CHECK(store.Map.at("A").Price == 2);
        CHECK(store.Shelves[0].Slots[0].Price == 3);
        CHECK(store.Pair[0].Price == 4);
        CHECK(store.Single.Price == 7);
        CHECK(store.Locked.GetPrice() == 5);
        CHECK(store.Vault[0].GetPrice() == 6);
        REQUIRE(store.Desk.size() == 1);
        CHECK(store.Desk[0].Price == 7);
        CHECK(store.Last == 2);
    }

    TEST_CASE("What was loaded halfway is put back") {
        ErrorLog log;
        Dealer::Van van;
        LoadSkipping("{ Usual: EF x, Own: EF x, Size: [4, [1]], Engines: [{ Power: 1 }, 3] }", van);
        CHECK(log.Errors.size() == 4);
        CHECK(van.Usual == Dealer::Plate());
        CHECK(van.Own == Dealer::Plate { "CD", 34 });
        CHECK(van.Size == std::pair<int, std::string> { 3, "big" });
        REQUIRE(van.Engines.size() == 1);
        CHECK(van.Engines[0].Power == 50);
    }

    TEST_CASE("A link that is no ID keeps the usual asset, and empties it without the scope as before") {
        const Ref<Sprite> usual = CreateRef<Sprite>();
        Dealer::Car car;
        car.Icon = usual;
        ErrorLog log;
        LoadSkipping("Icon: tree", car);
        CHECK(car.Icon.Get() == usual);
        CHECK(log.Errors.size() == 1);

        LoadValue(YAML::Load("Icon: tree"), car);
        CHECK_FALSE(car.Icon.Get());
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[1].find("A link to a Sprite has the broken ID tree") != std::string::npos);
    }
}
