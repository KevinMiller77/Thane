#include "DataTable.h"

#include <algorithm>
#include <map>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Row  );
    Str( Rows );

    LogStr( NoData,    "the Data of a data table must be a map with Row and Rows in it" );
    LogStr( NoRows,    "Rows must be a map from IDs to their fields" );
    LogStr( NoRowType, "a data table needs a Row, the name of the struct that its rows are" );
    LogStr( NoFields,  " needs its fields, such as { Price: 5 }, or {} if all have their defaults" );
    LogStr( NoMap,     " is a row that its own Save doesn't write as a map of fields" );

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
        for (const SavedRow& row : m_Rows) {
            const YAML::Node fields = row.GetFields();
            if (!IsMissing(fields) && !fields.IsMap())
                return row.ID + LogStr::NoMap;
        }

        return m_Mistakes.DescribeSaveProblem();
    }

    // GetAll gives the rows in the order of the file
    bool DataTable::HasSameOrder(const YAML::Node& data, const YAML::Node& other) const {
        const YAML::Node rows = data[Str::Rows], otherRows = other[Str::Rows];
        return std::equal(rows.begin(), rows.end(), otherRows.begin(), otherRows.end(), [](const auto& row, const auto& otherRow) {
            return row.first.Scalar() == otherRow.first.Scalar();
        });
    }

    void DataTable::Serialize(YAML::Node& data) const {
        YAML::Node rows(YAML::NodeType::Map);
        for (const SavedRow& row : m_Rows) {
            const YAML::Node given = row.GetFields();
            YAML::Node fields = IsMissing(given) ? YAML::Node(YAML::NodeType::Map) : YAML::Clone(given);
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

    void DataTable::SetRow(const std::string& type, const SavedRow& row) {
        const std::string name = GetFilePath().empty() ? GetCodeNameOrID() : GetFilePath().u8string();

        if (row.ID.empty()) {
            LOG_ERR("[Tables] A row of %s needs an ID\n", name.c_str());
            return;
        }

        if (!m_RowType.empty() && m_RowType != type) {
            LOG_ERR("[Tables] The rows of %s are of the type %s, so %s of the type %s can't be one\n", name.c_str(), m_RowType.c_str(), row.ID.c_str(), type.c_str());
            return;
        }

        m_RowType = type;
        const auto known = std::find_if(m_Rows.begin(), m_Rows.end(), [&](const SavedRow& other) { return other.ID == row.ID; });
        if (known != m_Rows.end())
            *known = row;
        else
            m_Rows.push_back(row);

        MarkDirty();
    }
}
