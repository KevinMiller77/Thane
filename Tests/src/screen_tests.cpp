#include <doctest/doctest.h>

#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    class Group : public Widget {};

    class Gauge : public Widget {
    public:
        Live<float> Angle = 0.0f;

    protected:
        Fields( Angle );
    };

    class NamedGauge : public Gauge {};

    struct TwoValues : Widget {
        Live<float> First;
        Live<float> Second;
        Fields( First, Second );
    };

    struct CopiedValue : Widget {
        explicit CopiedValue(const Live<float>& value) : Value(value) { Add<Gauge>(); }

        Live<float> Value;
        Fields( Value );
    };

    struct ListsNothing : Widget {
        Live<float> Value;
    };

    struct ListsNoNewOne : Gauge {
        Live<float> Value;
    };

    struct ListsOnlyTheNewOne final : Gauge {
        Live<float> Value;
        Fields( Value );
    };

    class TwoGauges : public Widget {
    public:
        TwoGauges()
            : Left(Add<Gauge>()), Right(Add<Gauge>()) {
            Right.SetName("Right");
        }

        Gauge& Left;
        Gauge& Right;
    };

    struct ChangedItsMind : Widget {
        ChangedItsMind() { Add<Gauge>().Remove(); }
    };

    struct LastWish : Widget {
        explicit LastWish(Widget& parent) : Parent(parent) {}

        ~LastWish() override {
            Clear();
            Parent.Clear();
            Parent.Add<Gauge>();
        }

        Widget& Parent;
    };

    struct Tracked : Widget {
        explicit Tracked(int& deleted) : Deleted(deleted) {}
        ~Tracked() override { Deleted++; }

        int& Deleted;
    };
}

TEST_SUITE("Screen") {
    TEST_CASE("A widget is named after its type and numbered, on the whole screen") {
        Screen screen;
        CHECK(screen.GetName() == "Screen");
        CHECK(screen.Add<Group>().GetName() == "Group");

        Group& group = screen.Add<Group>();
        CHECK(group.GetName() == "Group1");
        CHECK(group.Add<Group>().GetName() == "Group2");
        CHECK(group.Add<Gauge>().GetName() == "Gauge");
    }

    TEST_CASE("The second widget with one name gets a number") {
        Screen screen;
        Group& first = screen.Add<Group>();
        Gauge& second = first.Add<Gauge>();
        CHECK(first.SetName("Fuel") == "Fuel");
        CHECK(second.SetName("Fuel") == "Fuel1");
        CHECK(second.SetName("Fuel1") == "Fuel1");
        CHECK(second.SetName("") == "Gauge");
    }

    TEST_CASE("A widget that makes its own children gets them named on the screen") {
        Screen screen;
        screen.Add<Gauge>();
        TwoGauges& first = screen.Add<TwoGauges>();
        TwoGauges& second = screen.Add<TwoGauges>();

        CHECK(first.Left.GetName() == "Gauge1");
        CHECK(first.Right.GetName() == "Right");
        CHECK(second.GetName() == "TwoGauges1");
        CHECK(second.Left.GetName() == "Gauge2");
        CHECK(second.Right.GetName() == "Right1");
    }

    TEST_CASE("A removed widget gives its name back at once, and is deleted at the next update") {
        int deleted = 0;
        Screen screen;
        Group& group = screen.Add<Group>();
        Tracked& child = group.Add<Tracked>(deleted);

        group.Remove();
        group.Remove();
        child.Remove();
        CHECK(child.GetName() == "Tracked");
        CHECK(screen.Add<Group>().GetName() == "Group");
        CHECK(screen.Add<Tracked>(deleted).GetName() == "Tracked");

        CHECK(deleted == 0);
        screen.Update(0.0f);
        CHECK(deleted == 1);
    }

    TEST_CASE("Clear removes what is in a widget, and new ones can be added at once") {
        int deleted = 0;
        Screen screen;
        Group& group = screen.Add<Group>();
        group.Add<Tracked>(deleted);
        group.Add<Tracked>(deleted);

        group.Clear();
        CHECK(group.Add<Tracked>(deleted).GetName() == "Tracked");

        screen.Update(0.0f);
        CHECK(deleted == 2);
    }

    TEST_CASE("Remove on the screen itself or on a widget without one does nothing") {
        int deleted = 0;
        Screen screen;
        screen.Add<Tracked>(deleted);
        screen.Remove();
        screen.Update(0.0f);
        CHECK(deleted == 0);

        Group().Remove();
    }

    TEST_CASE("The screen's own name isn't one of its widgets' names") {
        Screen screen;
        Group& group = screen.Add<Group>();
        CHECK(group.SetName("Screen") == "Screen");

        CHECK(screen.SetName("Menu") == "Menu");
        CHECK(screen.Add<Group>().SetName("Menu") == "Menu");
        CHECK(screen.Add<Group>().SetName("Screen") == "Screen1");
        CHECK(screen.SetName("") == "Screen");
    }

    TEST_CASE("A child that is removed in the constructor takes no name") {
        Screen screen;
        screen.Add<ChangedItsMind>();
        CHECK(screen.Add<Gauge>().GetName() == "Gauge");
    }

    TEST_CASE("The destructor of a widget may still use its parent and its screen") {
        SUBCASE("When the screen goes") {
            Screen screen;
            Group& group = screen.Add<Group>();
            group.Add<LastWish>(group);
            group.Add<LastWish>(group);
            screen.Add<LastWish>(screen);
        }
        SUBCASE("When its parent goes without a screen") {
            Group group;
            group.Add<LastWish>(group);
            group.Add<LastWish>(group);
        }
        SUBCASE("When it was removed") {
            Screen screen;
            Group& group = screen.Add<Group>();
            group.Add<Gauge>();
            group.Add<LastWish>(group).Remove();
            group.Add<LastWish>(group).Remove();
            group.Add<Gauge>();

            screen.Update(0.0f);
            CHECK(group.Add<Gauge>().GetName() == "Gauge1");
        }
    }

    TEST_CASE("A widget of a game is asked for its values, also when a class made from it lists none") {
        float speed = 40.0f;
        Screen screen;
        Gauge& gauge = screen.Add<Gauge>();
        NamedGauge& named = screen.Add<Group>().Add<NamedGauge>();
        gauge.Angle = [&] { return speed; };
        named.Angle = [&] { return speed * 2.0f; };

        screen.Update(0.0f);
        CHECK(gauge.Angle.Get() == 40.0f);
        CHECK(named.Angle.Get() == 80.0f);

        speed = 60.0f;
        CHECK(gauge.Angle.Get() == 40.0f);
    }

    TEST_CASE("While a widget is hidden, only whether it is shown is asked, also for what is in it") {
        int asked = 0;
        bool isOpen = false;
        Screen screen;
        Group& group = screen.Add<Group>();
        group.IsShown = [&] { return isOpen; };
        group.Add<Gauge>().Angle = [&] { return (float)++asked; };

        screen.Update(0.0f);
        CHECK(asked == 0);

        isOpen = true;
        screen.Update(0.0f);
        CHECK(asked == 1);
    }

    TEST_CASE("A function of a widget can remove it, clear its parent and add others") {
        int deleted = 0;
        int asked = 0;
        Screen screen;
        Group& group = screen.Add<Group>();
        group.Add<Gauge>().Angle = [&] {
            group.Clear();
            for (int i = 0; i < 100; i++)
                group.Add<Tracked>(deleted);

            return 10.0f;
        };
        group.Add<Gauge>().Angle = [&] { return (float)++asked; };

        screen.Update(0.0f);
        CHECK(asked == 0);

        screen.Update(0.0f);
        CHECK(deleted == 0);
        CHECK(group.Add<Tracked>(deleted).GetName() == "Tracked100");
    }

    TEST_CASE("Once a function removes its widget or the parent, nothing in there is asked any more") {
        int asked = 0;
        const auto count = [&] { return (float)++asked; };
        Screen screen;
        Group& group = screen.Add<Group>();

        SUBCASE("The parent, by a child") {
            group.Add<Gauge>().Angle = [&] { group.Remove(); return 1.0f; };
        }
        SUBCASE("Itself, by IsShown") {
            group.IsShown = [&] { group.Remove(); return true; };
        }
        SUBCASE("Itself, by one of two values") {
            TwoValues& both = group.Add<TwoValues>();
            both.First = [&] { both.Remove(); return 1.0f; };
            both.Second = count;
            both.Add<Gauge>().Angle = count;
            screen.Update(0.0f);
            CHECK(asked == 0);
            return;
        }

        group.Add<Gauge>().Angle = count;
        screen.Update(0.0f);
        CHECK(asked == 0);
    }

    TEST_CASE("What a function removes is still there until the next update") {
        int deleted = 0;
        Screen screen;
        Tracked& tracked = screen.Add<Tracked>(deleted);
        Gauge& gauge = screen.Add<Gauge>();
        gauge.Angle = [&] { tracked.Remove(); return 1.0f; };

        screen.Update(0.0f);
        CHECK(deleted == 0);

        gauge.Angle = 1.0f;
        screen.Update(0.0f);
        CHECK(deleted == 1);
    }

    TEST_CASE("A value that isn't listed is an error that names the type, once") {
        ErrorLog log;
        Screen screen;
        screen.Add<TwoValues>();
        screen.Add<NamedGauge>();
        screen.Add<CopiedValue>(Live<float>(1.0f));
        CHECK(log.Errors.empty());

        screen.Add<ListsNothing>();
        screen.Add<ListsNothing>();
        screen.Add<ListsNoNewOne>();
        screen.Add<ListsOnlyTheNewOne>();
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[0].find("ListsNothing has a Live") != std::string::npos);
        CHECK(log.Errors[1].find("ListsNoNewOne has a Live") != std::string::npos);
        CHECK(log.Errors[2].find("ListsOnlyTheNewOne has a Live") != std::string::npos);
    }

    TEST_CASE("Get finds a widget by its name, anywhere on the screen, as its own type or one it is made from") {
        Screen screen;
        Group& group = screen.Add<Group>();
        NamedGauge& gauge = group.Add<NamedGauge>();
        gauge.SetName("Fuel");

        CHECK(&screen.Get<Group>("Group") == &group);
        CHECK(&screen.Get<NamedGauge>("Fuel") == &gauge);
        CHECK(&screen.Get<Gauge>("Fuel") == &gauge);
    }

    TEST_CASE("A name that isn't there is an error with the closest one, and gives a widget that isn't shown") {
        Screen screen;
        Gauge& gauge = screen.Add<Group>().Add<Gauge>();
        gauge.SetName("Continue");

        ErrorLog log;
        Gauge& standIn = screen.Get<Gauge>("Contineu");
        CHECK(&standIn != &gauge);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("no Contineu on Screen") != std::string::npos);
        CHECK(log.Errors[0].find("Did you mean Continue?") != std::string::npos);

        int asked = 0;
        int deleted = 0;
        CHECK(standIn.GetName() == "Gauge");
        standIn.Angle = [&] { return (float)++asked; };
        standIn.Add<Tracked>(deleted).Remove();
        standIn.Remove();
        screen.Update(0.0f);
        CHECK(asked == 0);
        CHECK(deleted == 1);
        CHECK(&screen.Get<Gauge>("Contineu") == &standIn);
    }

    TEST_CASE("Asking again each frame is one error for each name and type") {
        Screen screen;
        screen.Add<Group>();

        ErrorLog log;
        for (int frame = 0; frame < 3; frame++) {
            Gauge& gauge = screen.Get<Gauge>("Fuel");
            Group& group = screen.Get<Group>("Fuel");
            CHECK(static_cast<Widget*>(&gauge) != &group);
            CHECK(group.Add<Gauge>().SetName("Inside") == "Inside");
        }
        CHECK(log.Errors.size() == 2);

        screen.Get<Gauge>("Speed");
        CHECK(log.Errors.size() == 3);
    }

    TEST_CASE("On a screen without widgets, the error says so") {
        Screen screen;
        screen.Add<Gauge>().Remove();
        ErrorLog log;
        screen.Get<Gauge>("Continue");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Screen has no widgets") != std::string::npos);
    }

    TEST_CASE("A name of another type is an error that names both types") {
        Screen screen;
        Gauge& gauge = screen.Add<Gauge>();

        ErrorLog log;
        CHECK(static_cast<Widget*>(&screen.Get<Group>("Gauge")) != &gauge);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Gauge on Screen is a Gauge and not a Group") != std::string::npos);
    }

    TEST_CASE("A removed widget isn't found any more, and one with the same name is") {
        Screen screen;
        Group& old = screen.Add<Group>();
        old.Remove();
        Group& added = screen.Add<Group>();

        CHECK(&screen.Get<Group>("Group") == &added);
    }
}
