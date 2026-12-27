#pragma once

#include "RowWithText.h"

namespace Thane {
    class Toggle : public RowWithText {
    public:
        Live<bool> Value = false;
        OwnedFunction<void(bool)> OnChange;

        Toggle(const Live<Thane::Text>& text = {});

        Fields( Text, Value );

    protected:
        void OnPress() override;
        bool IsChosen() const override { return Value.Get(); }
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Toggle>(); }
    };
}
