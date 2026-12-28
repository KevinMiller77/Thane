#include "MacModifiers.h"

#include <IOKit/hidsystem/IOLLEvent.h>

namespace Thane {
    static const std::pair<uint64_t, KeyCode> s_Modifiers[] = {
        { NX_ALPHASHIFTMASK,       KeyCode::CapsLock },
        { NX_DEVICELSHIFTKEYMASK,  KeyCode::LeftShift },
        { NX_DEVICERSHIFTKEYMASK,  KeyCode::RightShift },
        { NX_DEVICELCTLKEYMASK,    KeyCode::LeftControl },
        { NX_DEVICERCTLKEYMASK,    KeyCode::RightControl },
        { NX_DEVICELALTKEYMASK,    KeyCode::Alt },
        { NX_DEVICERALTKEYMASK,    KeyCode::Alt },
        { NX_DEVICELCMDKEYMASK,    KeyCode::LeftSuper },
        { NX_DEVICERCMDKEYMASK,    KeyCode::RightSuper },
        { NX_NUMERICPADMASK,       KeyCode::NumLock }
    };

    // When the window gets the keys. Caps Lock that is on isn't a press. One that is held, such as Command from switching here, begins as up, or the game would hear a release without a press
    void MacModifiers::BeginWith(uint64_t held) { m_Held = held & NX_ALPHASHIFTMASK; }

    // macOS only tells which ones are held now, not which one changed. True for a press
    std::vector<MacModifiers::Change> MacModifiers::ChangeTo(uint64_t held) {
        const uint64_t changed = held ^ m_Held;
        m_Held = held;

        std::vector<Change> changes;
        for (const auto& [flag, key] : s_Modifiers) {
            if (changed & flag)
                changes.push_back({ key, (held & flag) != 0 });
        }

        return changes;
    }
}
