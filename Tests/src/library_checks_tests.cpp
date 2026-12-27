#include <doctest/doctest.h>

#include <optional>

#if defined(_LIBCPP_VERSION) && defined(THN_DEBUG)

TEST_SUITE("Library checks") {
    TEST_CASE("A Debug build on the Mac stops at an empty optional or an index past the end, as one on Windows does") {
        CHECK(_LIBCPP_HARDENING_MODE == _LIBCPP_HARDENING_MODE_DEBUG);
    }
}

#endif
