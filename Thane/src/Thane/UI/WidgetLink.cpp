#include "WidgetLink.h"

#include "Widget.h"

namespace Thane {
    // All links to a widget share one place, so the widget can empty them at once when it leaves its screen
    WidgetLink::WidgetLink(Widget* widget) {
        if (!widget || !widget->m_Screen)
            return;

        if (!widget->m_Linked)
            widget->m_Linked = CreateRef<LinkedWidget>(LinkedWidget { widget });
        m_Linked = widget->m_Linked;
    }
}
