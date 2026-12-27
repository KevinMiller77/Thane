#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>

#include "error_log.h"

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

    class Monster : public NativeScript {
    public:
        static inline Entity s_Corpse;
        static inline TimeHandle s_Fading;

    protected:
        void OnDestroy() override {
            s_Fading = GetScene()->AnimateValue(s_Corpse, &Fuel::Liters, 1.0f, { .Seconds = 1.0f, .OnDone = [] { s_Corpse.GetScene()->RemoveEntity(s_Corpse); } });
        }
    };

    struct Town {
        Town() { Car.AddComponent<Fuel>(); }

        Fuel& GetFuel() { return Car.GetComponent<Fuel>(); }
        void RunFrame(float seconds) { Calls.Update(seconds, seconds); }

        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());
        Entity Car = World->CreateEntity("Car");
        TimedCalls Calls;
    };
}

TEST_SUITE("AnimateValue") {
    TEST_CASE("It goes from where the value is to the given one, ends exactly there, and OnDone comes") {
        Town town;
        town.GetFuel().Liters = 2.0f;
        int done = 0;
        const TimeHandle animation = town.Calls.AnimateValue(town.Car, &Fuel::Liters, 0.1f, { .Seconds = 1.0f, .Ease = Ease::InQuad, .OnDone = [&] { done++; } });
        CHECK(town.GetFuel().Liters == 2.0f);
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == doctest::Approx(1.525f));
        CHECK(done == 0);
        town.RunFrame(0.6f);
        CHECK(town.GetFuel().Liters == 0.1f);
        CHECK(done == 1);
        CHECK_FALSE(animation.IsRunning());
    }

    TEST_CASE("Vectors and types of the game change as a whole, and an int is rounded") {
        Town town;
        town.Car.AddComponent<Purse>().Inside = { 10.0f };
        town.Calls.AnimateValue(town.Car, &Fuel::Place, { 4.0f, 8.0f }, { .Seconds = 1.0f });
        town.Calls.AnimateValue(town.Car, &Fuel::Color, { 1.0f, 0.0f, 0.0f, 1.0f }, { .Seconds = 1.0f });
        town.Calls.AnimateValue(town.Car, &Fuel::Coins, -3, { .Seconds = 1.0f });
        town.Calls.AnimateValue(town.Car, &Purse::Inside, { 20.0f }, { .Seconds = 1.0f });
        town.Calls.AnimateValue(town.Car, &TransformComponent::Translation, { 2.0f, 0.0f, 0.0f }, { .Seconds = 1.0f });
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
        CHECK(Animatable<int>);
        CHECK(Animatable<float>);
        CHECK(Animatable<Vec3f>);
        CHECK(Animatable<Money>);

        CHECK_FALSE(Animatable<bool>);
        CHECK_FALSE(Animatable<Mood>);
        CHECK_FALSE(Animatable<std::string>);
        CHECK_FALSE(Animatable<Vec2i>);
        CHECK_FALSE(Animatable<Fuel>);
    }

    TEST_CASE("With From it is there at once, and with GoesBack it ends there") {
        Town town;
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 3.0f, { .Seconds = 1.0f, .Times = 2, .GoesBack = true, .From = 1.0f });
        CHECK(town.GetFuel().Liters == 1.0f);
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == 2.0f);
        town.RunFrame(2.0f);
        CHECK(town.GetFuel().Liters == 1.0f);
    }

    TEST_CASE("With a delay it begins from where the value is by then, and so does From") {
        Town town;
        SUBCASE("From where it is") { town.Calls.AnimateValue(town.Car, &Fuel::Liters, 5.0f, { .Seconds = 1.0f, .Delay = 1.0f }); }
        SUBCASE("From a given value") { town.Calls.AnimateValue(town.Car, &Fuel::Liters, 5.0f, { .Seconds = 1.0f, .Delay = 1.0f, .From = 3.0f }); }

        CHECK(town.GetFuel().Liters == 0.0f);
        town.RunFrame(0.5f);
        town.GetFuel().Liters = 3.0f;
        town.RunFrame(1.0f);
        CHECK(town.GetFuel().Liters == 4.0f);
    }

    TEST_CASE("A second animation of the field takes over from where the value is, and the first ends without OnDone") {
        Town town;
        bool isFirstDone = false;
        const TimeHandle first = town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f, .OnDone = [&] { isFirstDone = true; } });
        const TimeHandle coins = town.Calls.AnimateValue(town.Car, &Fuel::Coins, 4, { .Seconds = 2.0f });
        town.RunFrame(0.5f);

        SUBCASE("At once") {
            town.Calls.AnimateValue(town.Car, &Fuel::Liters, 0.0f, { .Seconds = 1.0f });
            CHECK_FALSE(first.IsRunning());
            town.RunFrame(0.5f);
            CHECK(town.GetFuel().Liters == 1.0f);
        }

        SUBCASE("After a delay, and until then the first goes on") {
            town.Calls.AnimateValue(town.Car, &Fuel::Liters, 0.0f, { .Seconds = 1.0f, .Delay = 0.25f });
            CHECK(first.IsRunning());
            town.RunFrame(0.25f);
            CHECK_FALSE(first.IsRunning());
            town.RunFrame(1.0f);
            CHECK(town.GetFuel().Liters == 0.0f);
        }

        SUBCASE("From the list of another owner") {
            TimedCalls others;
            others.AnimateValue(town.Car, &Fuel::Liters, 0.0f, { .Seconds = 1.0f });
            CHECK_FALSE(first.IsRunning());
        }

        CHECK_FALSE(isFirstDone);
        CHECK(coins.IsRunning());
    }

    TEST_CASE("The same field of another entity goes on") {
        Town town;
        Entity bus = town.World->CreateEntity("Bus");
        bus.AddComponent<Fuel>();
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 1.0f, { .Seconds = 1.0f });
        town.Calls.AnimateValue(bus, &Fuel::Liters, 2.0f, { .Seconds = 1.0f });
        town.RunFrame(1.0f);
        CHECK(town.GetFuel().Liters == 1.0f);
        CHECK(bus.GetComponent<Fuel>().Liters == 2.0f);
    }

    TEST_CASE("What a script sets meanwhile is written over in the next frame") {
        Town town;
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f });
        town.GetFuel().Liters = 100.0f;
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == 2.0f);
    }

    TEST_CASE("Finished it has the last value now, also in its delay, and stopped it stays") {
        Town town;
        TimeHandle animation = town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f, .Delay = 0.5f });

        SUBCASE("Finished in the delay") {
            animation.Finish();
            CHECK(town.GetFuel().Liters == 4.0f);
        }

        SUBCASE("Stopped") {
            town.RunFrame(1.0f);
            animation.Stop();
            town.RunFrame(1.0f);
            CHECK(town.GetFuel().Liters == 2.0f);
        }
    }

    TEST_CASE("When the entity, its component or the scene goes, it ends quietly and without OnDone") {
        ErrorLog errors;
        std::function<void(Town&)> remove;
        SUBCASE("The entity") { remove = [](Town& town) { town.World->RemoveEntity(town.Car); }; }
        SUBCASE("The component") { remove = [](Town& town) { town.Car.RemoveComponent<Fuel>(); }; }
        SUBCASE("The scene") { remove = [](Town& town) { town.World = nullptr; }; }

        for (int times : { 1, Forever }) {
            for (float delay : { 0.0f, 0.5f }) {
                for (bool isFinished : { false, true }) {
                    CAPTURE(times);
                    CAPTURE(delay);
                    CAPTURE(isFinished);

                    Town town;
                    bool isDone = false;
                    TimeHandle animation = town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f, .Delay = delay, .Times = times, .OnDone = [&] { isDone = true; } });
                    remove(town);
                    if (isFinished)
                        animation.Finish();
                    else
                        town.RunFrame(1.0f);

                    CHECK_FALSE(animation.IsRunning());
                    CHECK_FALSE(isDone);
                }
            }
        }

        CHECK(errors.Errors.empty());
    }

    TEST_CASE("Without the entity or its component nothing is started, and the error names them") {
        Town town;
        ErrorLog errors;
        CHECK_FALSE(town.Calls.AnimateValue(Entity(), &Fuel::Liters, 1.0f, { .Seconds = 1.0f }).IsRunning());
        CHECK_FALSE(town.Calls.AnimateValue(town.Car, &Purse::Inside, { 1.0f }, { .Seconds = 1.0f }).IsRunning());
        REQUIRE(errors.Errors.size() == 2);
        CHECK(errors.Errors[1].find("Car has no Purse") != std::string::npos);
    }

    TEST_CASE("An OnDone that can't be called is an error, but not while the whole scene is left") {
        Town town;
        Monster::s_Corpse = town.Car;
        Entity monster = town.World->CreateEntity("Monster");
        monster.AddComponent<NativeScriptComponent>().Bind<Monster>();
        town.World->OnPlay();
        town.World->OnUpdateRuntime(0.0f);

        ErrorLog errors;
        SUBCASE("The monster goes") {
            town.World->RemoveEntity(monster);
            REQUIRE(errors.Errors.size() == 1);
            CHECK(errors.Errors[0].find("OnDone of AnimateValue can't be called") != std::string::npos);
        }

        SUBCASE("The scene is left") {
            town.World->OnStop();
            CHECK(errors.Errors.empty());
        }

        CHECK_FALSE(Monster::s_Fading.IsRunning());
    }

    TEST_CASE("In a long frame, one with a delay takes over at its time, before the first is over") {
        Town town;
        bool isFirstDone = false;
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f, .OnDone = [&] { isFirstDone = true; } });
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 9.0f, { .Seconds = 1.0f, .Delay = 0.5f, .From = 1.0f });
        town.RunFrame(1.25f);
        CHECK_FALSE(isFirstDone);
        CHECK(town.GetFuel().Liters == 7.0f);
    }

    TEST_CASE("It finds the component again when many more have moved it in memory") {
        Town town;
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f });
        town.RunFrame(0.25f);
        for (int i = 0; i < 5000; i++)
            town.World->CreateEntity().AddComponent<Fuel>();

        town.RunFrame(0.25f);
        CHECK(town.GetFuel().Liters == 2.0f);
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == 4.0f);
    }

    TEST_CASE("An easing that goes too far takes the value past its end, whatever its type") {
        Town town;
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 100.0f, { .Seconds = 1.0f, .Ease = Ease::OutBack });
        town.Calls.AnimateValue(town.Car, &Fuel::Coins, 100, { .Seconds = 1.0f, .Ease = Ease::OutBack });
        town.Calls.AnimateValue(town.Car, &Fuel::Place, { 100.0f, -100.0f }, { .Seconds = 1.0f, .Ease = Ease::OutBack });
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Liters == doctest::Approx(108.7697f));
        CHECK(town.GetFuel().Coins == 109);
        CHECK(town.GetFuel().Place.Y == doctest::Approx(-108.7697f));
        town.RunFrame(0.5f);
        CHECK(town.GetFuel().Coins == 100);
    }

    TEST_CASE("With UsesAppTime it goes on in slow motion and in a pause") {
        Town town;
        town.Calls.AnimateValue(town.Car, &Fuel::Liters, 4.0f, { .Seconds = 1.0f, .UsesAppTime = true });
        town.Calls.AnimateValue(town.Car, &Fuel::Coins, 4, { .Seconds = 1.0f });
        town.Calls.Update(0.25f, 0.5f);
        CHECK(town.GetFuel().Liters == 2.0f);
        CHECK(town.GetFuel().Coins == 1);
        town.Calls.UpdateInPause(0.25f);
        CHECK(town.GetFuel().Liters == 3.0f);
        CHECK(town.GetFuel().Coins == 1);
    }
}
