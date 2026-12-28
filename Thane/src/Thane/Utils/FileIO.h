#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace Thane {
    bool LoadFile(const std::filesystem::path& path, std::string& contents);
    bool LoadFile(const std::filesystem::path& path, std::vector<uint8_t>& contents);

    bool IsPortableFileName(const std::string& name);

    std::vector<std::filesystem::path> ListVisibleFiles(const std::filesystem::path& folder);

    std::error_code RenameFile(const std::filesystem::path& from, const std::filesystem::path& to);
    std::error_code RemoveFile(const std::filesystem::path& path);

    // Whatever goes wrong, the file holds either all of the old contents or all of the new
    bool SaveFile(const std::filesystem::path& path, const std::string& contents);
}
