#pragma once

#include <vector>

#include <yaml-cpp/yaml.h>

#include <Dialogue/DialogueStep.h>

namespace Thane {
    std::vector<DialogueStep> ReadSteps(const YAML::Node& saved);
}
