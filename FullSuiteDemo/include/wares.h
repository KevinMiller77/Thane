#pragma once

#include <filesystem>
#include <string>

#include <Thane.h>

namespace Demo {
    struct Ware {
        Thane::Text Name;
        int Price = 1;
        Thane::RowRef<Ware> ComesWith;

        Fields( Name, Price, ComesWith );
    };

    std::string DescribeWares();

    // Changes the file of the wares for as long as it lives
    class WaresFile {
    public:
        WaresFile();
        ~WaresFile();
        WaresFile(const WaresFile&) = delete;
        WaresFile& operator=(const WaresFile&) = delete;

        const std::string& GetOriginal() const { return m_Original; }
        void Write(const std::string& text);

    private:
        static std::filesystem::path GetFile();
        static std::filesystem::path GetKeptFile();
        static void PutBackAfterCrash();

        std::string m_Original;
        bool m_IsKept = false;
    };
}
