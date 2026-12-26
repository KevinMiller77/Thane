#include "PackagedFiles.h"

#include <Core/PlatformInfo.h>
#include <Core/ThaneCommon.h>

#if defined(THN_PLATFORM_MACOS)
#include <mach-o/dyld.h>
#endif

namespace Thane {
    static constexpr char s_ParentFolder[]      = "..";
#if defined(THN_PLATFORM_LINUX)
    static constexpr char s_LinkToThisProgram[] = "/proc/self/exe";
#endif

    Str( Resources );

    // Empty if the system doesn't say
    std::filesystem::path PackagedFiles::GetProgramFolder() {
#if defined(THN_PLATFORM_MACOS)
        char buffer[4096];
        uint32_t size = sizeof(buffer);
        if (_NSGetExecutablePath(buffer, &size) != 0)
            return {};

        std::error_code error;
        return std::filesystem::weakly_canonical(buffer, error).parent_path();
#elif defined(THN_PLATFORM_WINDOWS)
        std::wstring buffer(MAX_PATH, L'\0');
        DWORD length = GetModuleFileNameW(nullptr, buffer.data(), (DWORD)buffer.size());
        while (length == buffer.size()) {
            buffer.resize(buffer.size() * 2);
            length = GetModuleFileNameW(nullptr, buffer.data(), (DWORD)buffer.size());
        }

        return std::filesystem::path(buffer.substr(0, length)).parent_path();
#elif defined(THN_PLATFORM_LINUX)
        std::error_code error;
        return std::filesystem::read_symlink(s_LinkToThisProgram, error).parent_path();
#else
        return {};
#endif
    }

    // A packaged game has it beside the program, or in Resources of its Mac app. Any other uses the place it was built from
    std::filesystem::path PackagedFiles::Find(const std::string& name, const std::filesystem::path& builtInPath, const std::filesystem::path& programFolder) {
        if (programFolder.empty())
            return builtInPath;

        const std::filesystem::path file = std::filesystem::u8path(name);
        for (const std::filesystem::path& folder : { programFolder, programFolder / s_ParentFolder / Str::Resources }) {
            std::error_code error;
            if (std::filesystem::exists(folder / file, error))
                return (folder / file).lexically_normal();
        }

        return builtInPath;
    }
}
