#pragma once

#include <functional>
#include <string>

#include <yaml-cpp/yaml.h>

namespace Thane {
    void VisitComponents(const YAML::Node& entities, const std::string& name, const std::function<void(const YAML::Node&)>& visit);
}
