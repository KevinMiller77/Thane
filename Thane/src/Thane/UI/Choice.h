#pragma once

#include <cstddef>
#include <vector>

#include "RowWithText.h"

namespace Thane {
    class Choice : public RowWithText {
    public:
        std::vector<Thane::Text> Options;
        Live<size_t> Value;
        bool AsTabs = false;

        OwnedFunction<void(size_t)> OnChange;

        Choice(const Live<Thane::Text>& text = {});

        size_t GetChosen() const;

        Fields( Text, Options, Value, AsTabs );

    protected:
        void UpdateParts() override;
        bool OnMove(Side side) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Choice>(); }

    private:
        bool ChangesSideways() const override { return true; }
        void Choose(size_t option);
        void PlayPressOf(size_t option) const;
        void MakeArrows(Widget& parts);
        void MakeTabs(Widget& parts);

        std::vector<Thane::Text> m_ShownOptions;
        bool m_ShowsTabs = false;
    };
}
