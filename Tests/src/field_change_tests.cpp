#include <doctest/doctest.h>

#include <string>

#include <Thane.h>

using namespace Thane;

namespace {
    struct Fuel {
        float Liters = 0.0f;
        int Coins = 0;
        Vec2f Place;
        Vec4f Color;
    };

    struct Money {
        float Amount = 0.0f;

        Money operator+(const Money& other) const { return { Amount + other.Amount }; }
        Money operator-(const Money& other) const { return { Amount - other.Amount }; }
        Money operator*(float factor) const { return { Amount * factor }; }
    };

    struct Purse {
        Money Inside;
    };

    enum Mood { Calm, Angry };

    struct Town {
        Town() { Car.AddComponent<Fuel>(); }

        Fuel& GetFuel() { return Car.GetComponent<Fuel>(); }
        void RunFrame(float seconds) { Calls.Update(seconds, seconds); }

        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());
        Entity Car = World->CreateEntity("Car");
        TimedCalls Calls;
    };
}

TEST_SUITE("Change of a field") {
    TEST_CASE("It goes from where the value is to the given one, ends exactly there, and OnDone comes") {
        Town town;
        town.GetFuel().Liters = 2.0f;
        int done = 0;
        const TimeHandle change = town.Calls.Change(town.Car, &Fuel::Liters, 0.1f, { .Seconds = 1.0f, .Ease = Ease::InQuad, .OnDone = [&] { done++; } });
        CHECK(town.GetFuel().Liters == 2.0f);
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == doctest::Approx(1.525f));
        CHECK(done == 0);
        town.RunFrame(0.6f);
        CHECK(town.GetFuel().Liters == 0.1f);
        CHECK(done == 1);
        CHECK_FALSE(change.IsRunning());
    }

    TEST_CASE("Vectors and types of the game change as a whole, and an int is rounded") {
        Town town;
        town.Car.AddComponent<Purse>().Inside = { 10.0f };
        town.Calls.Change(town.Car, &Fuel::Place, { 4.0f, 8.0f }, { .Seconds = 1.0f });
        town.Calls.Change(town.Car, &Fuel::Color, { 1.0f, 0.0f, 0.0f, 1.0f }, { .Seconds = 1.0f });
        town.Calls.Change(town.Car, &Fuel::Coins, -3, { .Seconds = 1.0f });
        town.Calls.Change(town.Car, &Purse::Inside, { 20.0f }, { .Seconds = 1.0f });
        town.Calls.Change(town.Car, &TransformComponent::Translation, { 2.0f, 0.0f, 0.0f }, { .Seconds = 1.0f });
        town.RunFrame(0.25f);
        CHECK(town.GetFuel().Place == Vec2f(1.0f, 2.0f));
        CHECK(town.GetFuel().Color == Vec4f(0.25f, 0.0f, 0.0f, 0.25f));
        CHECK(town.GetFuel().Coins == -1);
        CHECK(town.Car.GetComponent<Purse>().Inside.Amount == 12.5f);
        CHECK(town.Car.GetComponent<TransformComponent>().Translation == Vec3f(0.5f, 0.0f, 0.0f));

        town.RunFrame(1.0f);
        CHECK(town.GetFuel().Coins == -3);
        CHECK(town.Car.GetComponent<Purse>().Inside.Amount == 20.0f);
    }

    TEST_CASE("Another type doesn't compile") {
        CHECK(Changeable<int>);
        CHECK(Changeable<float>);
        CHECK(Changeable<Vec3f>);
        CHECK(Changeable<Money>);

        CHECK_FALSE(Changeable<bool>);
        CHECK_FALSE(Changeable<Mood>);
        CHECK_FALSE(Changeable<std::string>);
        CHECK_FALSE(Changeable<Vec2i>);
        CHECK_FALSE(Changeable<Fuel>);
    }

    TEST_CASE("With From it is there at once, and with GoesBack it ends there") {
        Town town;
        town.Calls.Change(town.Car, &Fuel::Liters, 3.0f, { .Seconds = 1.0f, .Times = 2, .GoesBack = true, .From = 1.0f });
        CHECK(town.GetFuel().Liters == 1.0f);
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == 2.0f);
        town.RunFrame(2.0f);
        CHECK(town.GetFuel().Liters == 1.0f);
    }
}
