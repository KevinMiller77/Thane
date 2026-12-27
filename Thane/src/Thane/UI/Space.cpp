#include "Space.h"

#include "RowOrColumn.h"

namespace Thane {
    Size Space::GetWantedSize(int axis) const {
        const Size size = Widget::GetWantedSize(axis);
        const RowOrColumn* parent = dynamic_cast<const RowOrColumn*>(GetParent());

        return size.Kind == SizeKind::Content && parent && parent->m_Along == axis ? Size::Fill() : size;
    }
}
