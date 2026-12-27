#pragma once

#include <optional>
#include <string>

#include <Storage/Storage.h>
#include <Storage/Variables.h>

namespace Thane {
    struct KnownVariable {
        std::optional<Variables::Value> Default;
        StorageHome Home { Reach::EveryScene, Lifetime::Playthrough };

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);
    };

    struct VariableChanged {
        std::string Name;
        std::string SceneName;
    };
}
