#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS
#include <Platform/OS/MacOS/MacMouse.h>

using namespace Thane;

TEST_SUITE("MacMouse") {
    TEST_CASE("A double click that macOS tells again counts twice, not three times") {
        MacMouse mouse;

        CHECK(mouse.Press(MouseCode::ButtonLeft, 41));
        CHECK(mouse.Release(MouseCode::ButtonLeft, 41));
        CHECK(mouse.Press(MouseCode::ButtonLeft, 42));

        CHECK_FALSE(mouse.Press(MouseCode::ButtonLeft, 41));
        CHECK_FALSE(mouse.Release(MouseCode::ButtonLeft, 41));
        CHECK_FALSE(mouse.Press(MouseCode::ButtonLeft, 42));

        CHECK(mouse.Release(MouseCode::ButtonLeft, 42));
    }

    TEST_CASE("A press counts though the release before it was lost") {
        MacMouse mouse;

        CHECK(mouse.Press(MouseCode::ButtonLeft, 41));
        CHECK(mouse.Press(MouseCode::ButtonLeft, 42));
        CHECK(mouse.Release(MouseCode::ButtonLeft, 42));
    }

    TEST_CASE("A button that is up is let go though no release came") {
        MacMouse mouse;
        const uint64_t onlyRight = 1 << 1;

        mouse.Press(MouseCode::ButtonLeft, 41);
        mouse.Press(MouseCode::ButtonRight, 42);

        CHECK(mouse.ReleaseLost(onlyRight) == std::vector { MouseCode::ButtonLeft });
        CHECK(mouse.ReleaseLost(onlyRight).empty());

        CHECK_FALSE(mouse.Release(MouseCode::ButtonLeft, 41));
        CHECK(mouse.Release(MouseCode::ButtonRight, 42));
    }

    TEST_CASE("Another button with the same number is a press of its own") {
        MacMouse mouse;

        CHECK(mouse.Press(MouseCode::ButtonLeft, 41));
        CHECK(mouse.Press(MouseCode::ButtonMiddle, 41));
        CHECK_FALSE(mouse.Press(MouseCode::ButtonMiddle, 41));
    }

    TEST_CASE("Each click of a program that numbers none counts") {
        MacMouse mouse;

        for (int click = 0; click < 2; click++) {
            CHECK(mouse.Press(MouseCode::ButtonLeft, 0));
            CHECK(mouse.Release(MouseCode::ButtonLeft, 0));
        }
    }
}
#endif
