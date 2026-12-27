#include "FieldsYAML.h"

#include <algorithm>
#include <map>

#include <Core/ThaneCommon.h>
#include <Utils/StringOps.h>

namespace Thane {
    LogStr( Line,    " (line " );
    LogStr( NoValue, " has no value \"" );
    LogStr( LeftOut, "\", so it is left out" );

    // Data from a save is a copy, which has no line numbers
    std::string DescribeLine(const YAML::Mark& mark) {
        return mark.pos > 0 ? LogStr::Line + std::to_string(mark.line + 1) + ")" : "";
    }

    void WarnAboutUnknownValue(const YAML::Node& saved, std::string_view type) {
        std::string place = s_LoadedField.empty() ? "" : s_LoadedField + ": ";

        const std::string problem = place + std::string(type) + LogStr::NoValue + saved.Scalar() + LogStr::LeftOut + DescribeLine(saved.Mark());

        if (s_SkipsBrokenFields)
            LOG_ERR("[Storage] %s\n", problem.c_str());
        else
            LOG_WRN("[Storage] %s\n", problem.c_str());
    }

    void ReportBrokenValue(const YAML::Exception& error) {
        LOG_ERR("[Storage] %s can't be read%s, so it keeps its usual value: %s\n", s_LoadedField.c_str(), DescribeLine(error.mark).c_str(), error.msg.c_str());
    }

    void ReportNameTwice(const YAML::Node& name, std::string_view type) {
        const std::string place = s_LoadedField.empty() ? std::string(type) : s_LoadedField;
        LOG_ERR("[Storage] %s has \"%s\" twice%s. Only the first one is read\n", place.c_str(), name.Scalar().c_str(), DescribeLine(name.Mark()).c_str());
    }

    // In the order of FindSavedField
    static std::string FindReadName(const YAML::Node& saved, const std::string& field, const std::map<std::string, std::string>& renamed) {
        for (const auto& [oldName, newName] : renamed) {
            if (newName == field && saved[oldName])
                return oldName;
        }

        return field;
    }

    void ReportUnknownFields(const YAML::Node& saved, std::string_view type, const std::vector<std::string>& names, const std::map<std::string, std::string>& renamed) {
        if (!saved.IsMap())
            return;

        std::string place = s_LoadedField.empty() ? std::string(type) : s_LoadedField;

        std::map<std::string, std::string> namesByField;
        for (const auto& entry : saved) {
            const std::string& name = entry.first.Scalar();
            const auto newName = renamed.find(name);
            const std::string& field = newName != renamed.end() ? newName->second : name;

            const auto [first, isNew] = namesByField.insert({ field, name });
            if (!isNew && first->second == name) {
                ReportNameTwice(entry.first, type);
                continue;
            }

            if (!isNew)
                LOG_ERR("[Storage] %s has \"%s\" and \"%s\", two names of one field%s. Only %s is read\n", place.c_str(), first->second.c_str(), name.c_str(), DescribeLine(entry.first.Mark()).c_str(), FindReadName(saved, field, renamed).c_str());

            if (std::ranges::find(names, field) != names.end())
                continue;

            LOG_ERR("[Storage] %s has no field \"%s\"%s%s\n", place.c_str(), name.c_str(), DescribeLine(entry.first.Mark()).c_str(), SuggestClosest(name, names).c_str());
        }
    }
}
