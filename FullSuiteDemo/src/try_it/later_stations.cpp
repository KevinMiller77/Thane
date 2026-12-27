#include <try_it/stations.h>

namespace Demo {
    std::vector<StationPart> ListLaterParts() {
        return {
            { "3. Scroll and lists", {
                { "LongText", "A long text" },
                { "ManyItems", "1000 items" },
                { "ItemsOff", "Long runs of items that are off" },
                { "ItemsChange", "Items that come, go and change their height" },
                { "ListInScroll", "A list in a scroll, beside another list" }
            } },
            { "4. Letters", {
                { "Typewriter", "Lines typed letter by letter" },
                { "LiveValues", "A number that counts up, live values" },
                { "NarrowBoxes", "Long words, narrow boxes, other scales" }
            } },
            { "5. Motion", {
                { "OpenAndClose", "A screen opened and closed as fast as you can" },
                { "CloseWhileOpening", "Closed while it still opens" },
                { "EasedLooks", "Looks that ease" },
                { "Animated", "Widgets that animate, and go on the way" },
                { "Speeds", "Slow motion, pause and other speeds" }
            } },
            { "6. Time and moving", {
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
