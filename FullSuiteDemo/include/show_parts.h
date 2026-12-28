#pragma once

#include <string>
#include <vector>

#include <Thane.h>

namespace Demo {
    class Director;

    struct ShowPart {
        std::string Name;
        std::string Title;

        void (Director::*Write)();
    };

    const std::vector<ShowPart>& GetShowParts();

    // Without a name it is all of them
    struct PartChosen {
        std::string Name;
    };

    class PartsMenu : public Thane::AppState {
    public:
        PartsMenu();

        void OnAttach() override;
    };
}
