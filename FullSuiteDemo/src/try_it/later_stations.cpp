#include <try_it/stations.h>

namespace Demo {
    std::vector<StationPart> ListLaterParts() {
        return {
            { "6. Time and moving", {
                { "Speeds", "Slow motion, pause and other speeds" },
                { "Sequence", "A scene of a sequence" },
                { "Moving", "Moving to, along and after something" },
                { "SwitchMeanwhile", "Scenes switched in the middle of it" }
            } },
            { "7. The window", {
                { "WindowSize", "Any size, fullscreen and back" },
                { "UIScale", "The scale of the UI changed in an open menu" },
                { "OtherApp", "Another app comes to the front while a key is held" },
                { "GamepadsPlugged", "A gamepad unplugged and plugged in, two at once" }
            } },
            { "8. Play around", {
                { "RealMenu", "A real menu" },
                { "ShakeIt", "Shake it" }
            } }
        };
    }
}
