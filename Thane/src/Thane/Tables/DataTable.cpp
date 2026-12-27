#include "DataTable.h"

#include <map>

#include <Core/ThaneCommon.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Row  );
    Str( Rows );

    LogStr( NoData,    "the Data of a data table must be a map with Row and Rows in it" );
    LogStr( NoRows,    "Rows must be a map from IDs to their fields" );
    LogStr( NoRowType, "a data table needs a Row, the name of the struct that its rows are" );
    LogStr( NoFields,  " needs its fields, such as { Price: 5 }, or {} if all have their defaults" );

    // A file is written without the quotes of "3", which would make a number of a text
    static void KeepAsText(YAML::Node saved) {
        if (saved.IsScalar()) {
            double number = 0.0;
            bool isOn = false;
            if (IsMarkedAsText(saved) && (YAML::convert<double>::decode(saved, number) || YAML::convert<bool>::decode(saved, isOn)))
                MarkAsText(saved);
        }

        if (saved.IsSequence()) {
            for (YAML::Node item : saved)
                KeepAsText(item);
        }

        if (saved.IsMap()) {
            for (auto field : saved)
                KeepAsText(field.second);
        }
    }

    std::string DataTable::FindSaveProblem() const {
        return m_Mistakes.DescribeSaveProblem();
    }

    void DataTable::Serialize(YAML::Node& data) const {
        YAML::Node rows(YAML::NodeType::Map);
        for (const SavedRow& row : m_Rows) {
            YAML::Node fields = YAML::Clone(row.GetFields());
            KeepAsText(fields);
            rows.force_insert(row.ID, fields);
        }

        if (!m_RowType.empty())
            data[Str::Row] = m_RowType;
        data[Str::Rows] = rows;
    }

    void DataTable::LoadRows(const YAML::Node& rows) {
        std::map<std::string, int> linesByID;
        for (const auto& entry : rows) {
            const std::string id = ReadText(entry.first);
            const YAML::Node fields = entry.second;
            const auto first = linesByID.find(id);

            if (id.empty())
                m_Mistakes.LogNoID(entry.first);
            else if (first != linesByID.end())
                m_Mistakes.LogTwice(entry.first, id, first->second);
            else if (!fields.IsMap())
                m_Mistakes.Log(entry.first, id + LogStr::NoFields);
            else {
                linesByID[id] = GetLineInFile(entry.first);
                m_Rows.push_back({ id, [fields] { return fields; } });
            }
        }
    }

    bool DataTable::Deserialize(const YAML::Node& data, uint32_t version) {
        if (IsMissing(data))
            return true;
        if (!data.IsMap())
            throw YAML::RepresentationException(data.Mark(), LogStr::NoData);

        const YAML::Node rows = FindFirstWithValue(data, Str::Rows);
        if (!IsMissing(rows) && !rows.IsMap())
            throw YAML::RepresentationException(rows.Mark(), LogStr::NoRows);

        bool hasUnknownKey = false;
        std::map<std::string, int> linesByKey;
        for (const auto& entry : data) {
            const std::string key = ReadText(entry.first);
            const auto first = linesByKey.find(key);

            if (key != Str::Row && key != Str::Rows) {
                hasUnknownKey = true;
                m_Mistakes.LogUnknownKey(entry.first, data, { Str::Rows, Str::Row });
            } else if (first != linesByKey.end()) {
                m_Mistakes.LogTwice(entry.first, key, first->second);
            } else if (!IsMissing(entry.second)) {
                linesByKey[key] = GetLineInFile(entry.first);
            }
        }

        const YAML::Node rowType = FindFirstWithValue(data, Str::Row);
        const bool needsRowType = !IsMissing(rowType) || rows.size() > 0;
        const bool isMisspelled = !data[Str::Row] && hasUnknownKey;

        m_RowType = ReadText(rowType);
        if (m_RowType.empty() && needsRowType && !isMisspelled)
            m_Mistakes.Log(data, LogStr::NoRowType);

        LoadRows(rows);

        return true;
    }
}
