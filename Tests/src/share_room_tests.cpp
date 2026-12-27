#include <doctest/doctest.h>

#include <UI/ShareRoom.h>

using namespace Thane;

namespace {
    void CheckSizes(std::vector<RoomShare> shares, float room, const std::vector<float>& sizes) {
        ShareRoom(shares, room);
        for (size_t i = 0; i < sizes.size(); i++)
            CHECK(shares[i].Size == doctest::Approx(sizes[i]));
    }
}

TEST_SUITE("ShareRoom") {
    TEST_CASE("Room is shared by the shares") {
        CheckSizes({ {}, { .Shares = 2.0f }, {} }, 400.0f, { 100.0f, 200.0f, 100.0f });
        CheckSizes({ { .Shares = 0.5f } }, 400.0f, { 400.0f });
        CheckSizes({}, 400.0f, {});
    }

    TEST_CASE("What one can't use because of its limits goes to the others") {
        CheckSizes({ { .Largest = 100.0f }, {}, {} }, 1000.0f, { 100.0f, 450.0f, 450.0f });
        CheckSizes({ { .Smallest = 600.0f }, {}, {} }, 1000.0f, { 600.0f, 200.0f, 200.0f });
        CheckSizes({ { .Largest = 100.0f }, { .Largest = 200.0f } }, 1000.0f, { 100.0f, 200.0f });
    }

    TEST_CASE("One that takes more can bring another one back under its largest size") {
        CheckSizes({ { .Largest = 300.0f }, { .Smallest = 600.0f }, {} }, 1000.0f, { 200.0f, 600.0f, 200.0f });
    }

    TEST_CASE("All of the room is used, also when the shares don't divide it evenly") {
        CheckSizes({ { .Shares = 3.0f }, { .Shares = 3.0f }, { .Smallest = 300.0f } }, 900.0f, { 300.0f, 300.0f, 300.0f });
    }

    TEST_CASE("Without room or without shares, each is at its smallest") {
        for (float room : { 0.0f, -50.0f })
            CheckSizes({ {}, { .Smallest = 50.0f } }, room, { 0.0f, 50.0f });

        CheckSizes({ { .Shares = 0.0f }, { .Shares = -1.0f, .Smallest = 20.0f } }, 100.0f, { 0.0f, 20.0f });
        CheckSizes({ { .Shares = 0.0f }, {} }, 100.0f, { 0.0f, 100.0f });
    }

    TEST_CASE("The smallest size wins against the largest") {
        CheckSizes({ { .Smallest = 80.0f, .Largest = 40.0f }, {} }, 100.0f, { 80.0f, 20.0f });
    }
}
