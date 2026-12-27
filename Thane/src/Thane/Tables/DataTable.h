#pragma once

#include <functional>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Asset/Asset.h>
#include <Asset/FileMistakes.h>
#include <Core/ThaneInternal.h>

namespace Thane {
    struct SavedRow {
        std::string ID;
        std::function<YAML::Node()> GetFields;
    };

    class DataTable : public Asset {
    public:
        static constexpr const char* TypeName = "DataTable";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    THANE_INTERNAL:
        const std::string& GetRowType() const { return m_RowType; }
        const std::vector<SavedRow>& GetRows() const { return m_Rows; }

    private:
        std::string FindSaveProblem() const override;

        void LoadRows(const YAML::Node& rows);

        std::string m_RowType;
        std::vector<SavedRow> m_Rows;

        FileMistakes m_Mistakes { *this };
    };
}
