#pragma once

#include <vector>

#include <yaml-cpp/yaml.h>

#include <Dialogue/DialogueStep.h>

namespace Thane {
    YAML::Node WriteSteps(const std::vector<DialogueStep>& steps);
}
