#pragma once

#include <try_it/try_state.h>

namespace Demo {
    class AllPages : public TryState {
    public:
        AllPages();

        void OnDetach() override;

    protected:
        void BuildScreens() override;
    };
}
