#pragma once

#include <vector>

#include <Text/Text.h>

#include "Row.h"

namespace Thane {
    class RowWithText : public Row {
    public:
        Live<Thane::Text> Text;

        Fields( Text );

    protected:
        explicit RowWithText(const Live<Thane::Text>& text);

        void UpdateParts() override;
        bool CanFocus() const override { return true; }

        template<typename T>
        T* FindPart() const {
            for (Widget* child : GetChildren()) {
                if (T* part = dynamic_cast<T*>(child))
                    return part;
            }

            return nullptr;
        }
    };
}
