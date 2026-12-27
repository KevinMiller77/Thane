#pragma once

#include <compare>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

namespace Thane {
    struct StoredThing {
        std::string ID;
        std::optional<std::string> BuiltIn;

        auto operator<=>(const StoredThing& other) const = default;
    };

    struct StoredEntities {
        std::map<std::string, YAML::Node> Changed;
        std::set<std::string> Removed;
        std::vector<YAML::Node> Added;

        using Goes = std::function<bool(const StoredThing& thing, bool isInOneThatStays)>;

        std::set<StoredThing> FindAdded() const;
        void TakeOut(const Goes& goes);
        void TakeOut(const std::set<StoredThing>& things);
        void TakeOutThoseOf(const std::string& scene);

        void Save(YAML::Node& data) const;
        static bool IsReadable(const YAML::Node& data);
        static StoredEntities Load(const YAML::Node& data);
    };
}
