#include "FileIO.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <chrono>
#include <fstream>
#include <functional>
#include <thread>

#include <Core/ThaneCommon.h>
#include <Utils/GUID.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#if defined(_WIN32)
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Thane {
    Str( con );
    Str( prn );
    Str( aux );
    Str( nul );

    Str( com );
    Str( lpt );

    static constexpr char s_TemporaryExtension[] = ".tmp";

    static constexpr char s_ForbiddenLetters[]   = "<>:\"/\\|?*";

#if defined(_WIN32)
    static constexpr int s_FileTries = 5;
#else
    static constexpr int s_FileTries = 1;
#endif

    static constexpr std::chrono::milliseconds s_BetweenTries { 20 };

    static FILE* OpenForWriting(const std::filesystem::path& path) {
#if defined(_WIN32)
        return _wfopen(path.c_str(), L"wb");
#else
        return fopen(path.c_str(), "wb");
#endif
    }

    // On the Mac fsync leaves it in the memory of the disk, which a power cut empties. Not every disk knows the other call
    static bool FlushToDisk(FILE* file) {
        if (fflush(file) != 0)
            return false;

#if defined(_WIN32)
        return _commit(_fileno(file)) == 0;
#elif defined(F_FULLFSYNC)
        return fcntl(fileno(file), F_FULLFSYNC) == 0 || fsync(fileno(file)) == 0;
#else
        return fsync(fileno(file)) == 0;
#endif
    }

    static bool WriteAll(const std::filesystem::path& path, const std::string& contents) {
        FILE* file = OpenForWriting(path);
        if (!file)
            return false;

        bool written = fwrite(contents.data(), 1, contents.size(), file) == contents.size();
        written = FlushToDisk(file) && written;

        return fclose(file) == 0 && written;
    }

    template<typename Contents>
    static bool ReadAll(const std::filesystem::path& path, Contents& contents) {
        std::ifstream file(path, std::ios::binary);
        std::error_code error;
        uintmax_t size = std::filesystem::file_size(path, error);

        if (!file || error) {
            LOG_ERR("[FileIO] Couldn't open %s\n", path.u8string().c_str());
            return false;
        }

        contents.resize((size_t)size);
        file.read((char*)contents.data(), (std::streamsize)size);

        return file.good();
    }

    bool LoadFile(const std::filesystem::path& path, std::string& contents) {
        return ReadAll(path, contents);
    }

    bool LoadFile(const std::filesystem::path& path, std::vector<uint8_t>& contents) {
        return ReadAll(path, contents);
    }

    // Windows opens the device instead of a file, whatever the extension is
    static bool IsWindowsDevice(const std::string& name) {
        std::string device = ToLowercase(name.substr(0, name.find('.')));
        if (device.size() == 4 && std::isdigit((unsigned char)device.back()))
            return device.compare(0, 3, Str::com) == 0 || device.compare(0, 3, Str::lpt) == 0;

        return device == Str::con || device == Str::prn || device == Str::aux || device == Str::nul;
    }

    bool IsPortableFileName(const std::string& name) {
        if (name.empty() || name.front() == '.' || name.back() == '.' || name.back() == ' ')
            return false;

        if (std::any_of(name.begin(), name.end(), [](unsigned char letter) { return letter < ' '; }) || name.find_first_of(s_ForbiddenLetters) != std::string::npos)
            return false;

        return !IsWindowsDevice(name);
    }

    std::vector<std::filesystem::path> ListVisibleFiles(const std::filesystem::path& folder) {
        std::vector<std::filesystem::path> files;

        std::error_code error;
        std::filesystem::recursive_directory_iterator file(folder, error), end;
        for (; !error && file != end; file.increment(error)) {
            bool isHidden = file->path().filename().u8string()[0] == '.';
            if (isHidden)
                file.disable_recursion_pending();
            else if (!file->is_directory(error))
                files.push_back(file->path());
        }

        if (error)
            LOG_ERR("[FileIO] Couldn't read all of %s: %s\n", folder.u8string().c_str(), error.message().c_str());

        std::sort(files.begin(), files.end());

        return files;
    }

    // On Windows a virus scanner or a backup can have a file open for a moment, and then it can't be renamed, replaced or removed
    static std::error_code TryUntilFree(const std::function<void(std::error_code& error)>& change) {
        std::error_code error;
        for (int i = 0; i < s_FileTries; i++) {
            if (i > 0)
                std::this_thread::sleep_for(s_BetweenTries);

            change(error);
            if (!error)
                break;
        }

        return error;
    }

    // Takes the place of a file that is already there
    std::error_code RenameFile(const std::filesystem::path& from, const std::filesystem::path& to) {
        return TryUntilFree([&](std::error_code& error) { std::filesystem::rename(from, to, error); });
    }

    // One that isn't there is no error
    std::error_code RemoveFile(const std::filesystem::path& path) {
        return TryUntilFree([&](std::error_code& error) { std::filesystem::remove(path, error); });
    }

    bool SaveFile(const std::filesystem::path& path, const std::string& contents) {
        std::error_code error;
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path(), error);

        // In the same folder, because a rename only replaces a file in one step within a disk
        std::filesystem::path temporary = path;
        temporary += "." + GUID::Generate().ToString() + s_TemporaryExtension;

        if (!WriteAll(temporary, contents)) {
            LOG_ERR("[FileIO] Couldn't write %s\n", path.u8string().c_str());
            std::filesystem::remove(temporary, error);
            return false;
        }

        error = RenameFile(temporary, path);
        if (error) {
            LOG_ERR("[FileIO] Couldn't replace %s: %s\n", path.u8string().c_str(), error.message().c_str());
            std::filesystem::remove(temporary, error);
            return false;
        }

        return true;
    }
}
