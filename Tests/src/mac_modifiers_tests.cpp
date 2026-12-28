#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <IOKit/hidsystem/IOLLEvent.h>

#include <Platform/OS/MacOS/MacModifiers.h>

using namespace Thane;

namespace {
    using Changes = std::vector<MacModifiers::Change>;

    constexpr uint64_t s_CapsLock = NX_ALPHASHIFTMASK;
    constexpr uint64_t s_Shift    = NX_DEVICELSHIFTKEYMASK;
    constexpr uint64_t s_Command  = NX_DEVICELCMDKEYMASK;
}

TEST_SUITE("MacModifiers") {
    TEST_CASE("Each one that changes is told alone") {
        MacModifiers modifiers;
        CHECK(modifiers.ChangeTo(s_Shift) == Changes { { KeyCode::LeftShift, true } });
        CHECK(modifiers.ChangeTo(s_Shift | s_CapsLock) == Changes { { KeyCode::CapsLock, true } });
        CHECK(modifiers.ChangeTo(s_CapsLock) == Changes { { KeyCode::LeftShift, false } });
        CHECK(modifiers.ChangeTo(s_CapsLock).empty());
        CHECK(modifiers.ChangeTo(0) == Changes { { KeyCode::CapsLock, false } });
    }

    TEST_CASE("Caps Lock that is on when the window gets the keys isn't a press") {
        MacModifiers modifiers;
        modifiers.BeginWith(s_CapsLock);
        CHECK(modifiers.ChangeTo(s_CapsLock | s_Shift) == Changes { { KeyCode::LeftShift, true } });
        CHECK(modifiers.ChangeTo(s_CapsLock) == Changes { { KeyCode::LeftShift, false } });
        CHECK(modifiers.ChangeTo(0) == Changes { { KeyCode::CapsLock, false } });

        modifiers.BeginWith(0);
        CHECK(modifiers.ChangeTo(s_CapsLock) == Changes { { KeyCode::CapsLock, true } });
    }

    TEST_CASE("The keys that brought the window to the front aren't let go in the game") {
        MacModifiers modifiers;
        modifiers.BeginWith(s_Command);
        CHECK(modifiers.ChangeTo(0).empty());
    }
}

#endif
