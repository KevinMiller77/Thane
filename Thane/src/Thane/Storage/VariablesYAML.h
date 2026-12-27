#pragma once

#include <optional>

#include <yaml-cpp/yaml.h>

#include <Storage/Variables.h>

namespace Thane {
    std::optional<Variables::Value> ReadVariable(const YAML::Node& saved);
}

namespace YAML {
    template<>
    struct convert<Thane::Variables::Value> {
        static Node encode(const Thane::Variables::Value& value);
        static bool decode(const Node& saved, Thane::Variables::Value& value);
    };
}
