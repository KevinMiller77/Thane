#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    class Group : public Widget {};

    class Gauge : public Widget {};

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
        screen.Update();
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

        screen.Update();
        CHECK(deleted == 2);
    }

    TEST_CASE("Remove on the screen itself or on a widget without one does nothing") {
        int deleted = 0;
        Screen screen;
        screen.Add<Tracked>(deleted);
        screen.Remove();
        screen.Update();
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

            screen.Update();
            CHECK(group.Add<Gauge>().GetName() == "Gauge1");
        }
    }
}
