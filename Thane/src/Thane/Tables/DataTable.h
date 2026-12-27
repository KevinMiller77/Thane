#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/FileMistakes.h>
#include <Core/ThaneInternal.h>
#include <Storage/FieldsYAML.h>
#include <Utils/TypeName.h>

namespace Thane {
    struct SavedRow {
        std::string ID;
        std::function<YAML::Node()> GetFields;
    };

    template<typename T>
    concept IsRowType = HasOwnSave<T> || (HasFields<T> && !HasConverter<T> && !IsMapType<T> && !IsListType<T> && !IsArrayType<T> && !IsPairType<T>);

    class DataTable : public Asset {
    public:
        static constexpr const char* TypeName = "DataTable";
        const char* GetTypeName() const override { return TypeName; }

        template<typename T>
        void Set(const std::string& id, const T& row) {
            static_assert(IsRowType<T>, "A row is a struct with fields, or one with its own Save and Load");

            SetRow(Thane::GetTypeName<T>(), { id, [row] { return SaveValue(row); } });
        }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    THANE_INTERNAL:
        const std::string& GetRowType() const { return m_RowType; }
        const std::vector<SavedRow>& GetRows() const { return m_Rows; }

    private:
        std::string FindSaveProblem() const override;
        bool HasSameOrder(const YAML::Node& data, const YAML::Node& other) const override;

        void LoadRows(const YAML::Node& rows);
        void SetRow(const std::string& type, const SavedRow& row);

        std::string m_RowType;
        std::vector<SavedRow> m_Rows;

        FileMistakes m_Mistakes { *this };
    };
}
