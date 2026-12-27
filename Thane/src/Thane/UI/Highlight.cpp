#include "Highlight.h"

#include "WidgetLink.h"

namespace Thane {
    struct HighlightState {
        WidgetLink Seen;
        HighlightedBy By = HighlightedBy::Mouse;
    };

    static HighlightState s_Highlight;

    void Highlight::Use(HighlightedBy by) { s_Highlight.By = by; }
    bool Highlight::IsByKeys() { return s_Highlight.By != HighlightedBy::Mouse; }

    // A mouse that is used beside all widgets leaves the highlight where it is, but the next menu opens without one
    void Highlight::HearMouse() {
        if (IsByKeys())
            s_Highlight.By = HighlightedBy::KeysUntilNextMenu;
    }

    void Highlight::OpenNextMenu() {
        if (s_Highlight.By == HighlightedBy::KeysUntilNextMenu)
            s_Highlight.By = HighlightedBy::Mouse;
    }

    // Where the player sees it or has just moved it to, so a key can count there. There is one for the whole app
    void Highlight::MoveTo(Widget* widget) { s_Highlight.Seen = widget; }
    Widget* Highlight::Get() { return s_Highlight.Seen; }

    void Highlight::Reset() { s_Highlight = {}; }
}
