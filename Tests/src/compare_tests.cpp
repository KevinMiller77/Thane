#include <doctest/doctest.h>

#include <string>

#include <Utils/Compare.h>

using namespace Thane;

namespace {
    std::string FindTrueSigns(float value, float wanted) {
        std::string signs;
        for (const auto& [op, sign] : GetCompareSigns()) {
            if (IsComparisonTrue(value, op, wanted))
                signs += sign + " ";
        }

        return signs;
    }
}

TEST_SUITE("Compare") {
    TEST_CASE("Each sign is true for the right values") {
        CHECK(FindTrueSigns(1.0f, 2.0f) == "< <= != ");
        CHECK(FindTrueSigns(2.0f, 2.0f) == ">= <= == ");
        CHECK(FindTrueSigns(3.0f, 2.0f) == "> >= != ");
    }

    TEST_CASE("Each value has the sign that files use") {
        CHECK(GetCompareSigns() == EnumNames<Compare> {
            { Compare::Greater, ">" }, { Compare::GreaterEqual, ">=" }, { Compare::Less, "<" },
            { Compare::LessEqual, "<=" }, { Compare::Equal, "==" }, { Compare::NotEqual, "!=" }
        });
    }
}
