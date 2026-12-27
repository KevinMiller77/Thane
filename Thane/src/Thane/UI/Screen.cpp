#include "Screen.h"

#include <Core/ThaneCommon.h>
#include <Debugging/Instrumentor.h>

namespace Thane {
    Str( Screen );

    Screen::Screen() {
        m_TypeName = Str::Screen;
        m_Name = Str::Screen;
        m_Screen = this;
    }

    // While its names are still there, because the destructor of a widget may use them
    Screen::~Screen() {
        Clear();
        m_Screen = nullptr;
        DeleteRemoved();
    }

    void Screen::Update() {
        THN_PROFILE_FUNCTION();
        DeleteRemoved();
        UpdateValues();
    }
}
