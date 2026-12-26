#pragma once

#include <filesystem>
#include <string>

namespace Thane::PackagedFiles {
    std::filesystem::path GetProgramFolder();
    std::filesystem::path Find(const std::string& name, const std::filesystem::path& builtInPath, const std::filesystem::path& programFolder = GetProgramFolder());
}
