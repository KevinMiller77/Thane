#include <doctest/doctest.h>

#include <Utils/StringOps.h>

using namespace Thane;

TEST_SUITE("StringOps") {
    TEST_CASE("Only the capital letters of a text change to lowercase") {
        CHECK(ToLowercase("LeftStick 2.PNG") == "leftstick 2.png");
        CHECK(ToLowercase("B\u00c4ume") == "b\u00c4ume");
        CHECK(ToLowercase("").empty());
    }

    TEST_CASE("The suggestion is the closest one, and capitals make no difference") {
        CHECK(SuggestClosest("SOFT", { "SLOT", "Soft" }) == ". Did you mean Soft?");
        CHECK(SuggestClosest("COUT", { "Note", "Count" }) == ". Did you mean Count?");
        CHECK(SuggestClosest("Sofd", { "Hard", "Soft" }) == ". Did you mean Soft?");
        CHECK(SuggestClosest("Soft", {}).empty());
    }
}
