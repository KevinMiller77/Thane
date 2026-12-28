#include <wares.h>

#include <Utils/FileIO.h>
#include <save_files.h>

using namespace Thane;

namespace Demo {
    std::string DescribeWares() {
        std::string wares;
        for (const auto& [id, ware] : Tables::GetAll<Ware>())
            wares += ware.Name.Get() + ", " + std::to_string(ware.Price) + " coins" + (ware.ComesWith.IsEmpty() ? "" : ", with: " + ware.ComesWith->Name.Get()) + "\n";

        return wares;
    }

    // The table is part of the repo, so its text also lies beside the saves until it is put back
    WaresFile::WaresFile() {
        PutBackAfterCrash();

        std::error_code error;
        std::filesystem::create_directories(GetKeptFile().parent_path(), error);
        m_IsKept = LoadFile(GetFile(), m_Original) && !m_Original.empty() && SaveFile(GetKeptFile(), m_Original);
    }

    WaresFile::~WaresFile() {
        if (!m_IsKept || !SaveFile(GetFile(), m_Original))
            return;

        std::error_code error;
        std::filesystem::remove(GetKeptFile(), error);
    }

    void WaresFile::Write(const std::string& text) {
        if (m_IsKept)
            SaveFile(GetFile(), text);
    }

    std::filesystem::path WaresFile::GetFile() {
        return AssetManager::GetAssetFolder() / "tables/TryWares.thebble";
    }

    std::filesystem::path WaresFile::GetKeptFile() {
        return GetSaveFile(Str::Demo).parent_path() / "TryWares.original";
    }

    void WaresFile::PutBackAfterCrash() {
        std::string kept;
        if (std::filesystem::exists(GetKeptFile()) && LoadFile(GetKeptFile(), kept) && !kept.empty())
            SaveFile(GetFile(), kept);
    }
}
