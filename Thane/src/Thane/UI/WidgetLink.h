#pragma once

#include <Core/Ref.h>

namespace Thane {
    class Widget;

    struct LinkedWidget {
        Widget* Here = nullptr;
    };

    class WidgetLink {
    public:
        WidgetLink() = default;
        WidgetLink(Widget* widget);

        Widget* Get() const { return m_Linked ? m_Linked->Here : nullptr; }
        Widget* operator->() const { return Get(); }
        operator Widget*() const { return Get(); }

    private:
        Ref<LinkedWidget> m_Linked;
    };
}
