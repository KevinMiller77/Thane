#pragma once

#include "RowWithText.h"

namespace Thane {
    class Button : public RowWithText {
    public:
        OwnedFunction<void()> OnClick;

        Button(const Live<Thane::Text>& text = {}) : RowWithText(text) { Spread = Thane::Spread::Center; }

        Fields( Text );

    protected:
        void OnPress() override { OnClick(); }
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Button>(); }
    };
}
