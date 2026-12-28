#include <doctest/doctest.h>

#include <Utils/StringOps.h>

using namespace Thane;

TEST_SUITE("StringOps") {
    TEST_CASE("Only the capital letters of a text change to lowercase") {
        CHECK(ToLowercase("LeftStick 2.PNG") == "leftstick 2.png");
        CHECK(ToLowercase("B\u00c4ume") == "b\u00c4ume");
        CHECK(ToLowercase("").empty());
    }

    TEST_CASE("Names are sorted as a person does it, with their numbers by size") {
        const std::vector<std::string> sorted = { "", "0", "00", "1", "a", "a1b2", "a1b10", "a01c", "a2", "a10", "a99999999999999999999998", "a99999999999999999999999", "b" };
        for (size_t i = 0; i < sorted.size(); i++) {
            for (size_t j = 0; j < sorted.size(); j++) {
                CAPTURE(sorted[i]);
                CAPTURE(sorted[j]);
                CHECK(ComesBeforeByNumber(sorted[i], sorted[j]) == (i < j));
            }
        }
    }

    TEST_CASE("The suggestion is the closest one, and capitals make no difference") {
        CHECK(SuggestClosest("SOFT", { "SLOT", "Soft" }) == ". Did you mean Soft?");
        CHECK(SuggestClosest("COUT", { "Note", "Count" }) == ". Did you mean Count?");
        CHECK(SuggestClosest("Sofd", { "Hard", "Soft" }) == ". Did you mean Soft?");
        CHECK(SuggestClosest("Soft", {}).empty());
    }
}
