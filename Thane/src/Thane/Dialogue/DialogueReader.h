#pragma once

#include <map>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Dialogue/DialogueStep.h>

namespace Thane {
    std::map<std::string, std::string> ReadNotes(const YAML::Node& saved);
    std::vector<DialogueStep> ReadSteps(const YAML::Node& saved);
}
