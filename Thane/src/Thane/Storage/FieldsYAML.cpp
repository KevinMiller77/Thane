#include "FieldsYAML.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Utils/StringOps.h>

namespace Thane {
    LogStr( Line,       " (line " );
    LogStr( DidYouMean, ". Did you mean " );

    // Data from a save is a copy, which has no line numbers
    static std::string GetLine(const YAML::Node& saved) {
        return saved.Mark().pos > 0 ? LogStr::Line + std::to_string(saved.Mark().line + 1) + ")" : "";
    }

    void WarnAboutUnknownValue(const YAML::Node& saved, std::string_view type) {
        std::string place = s_LoadedField.empty() ? "" : s_LoadedField + ": ";

        LOG_WRN("[Storage] %s%s has no value \"%s\", so it is left out%s\n", place.c_str(), std::string(type).c_str(), saved.Scalar().c_str(), GetLine(saved).c_str());
    }

    void ReportUnknownFields(const YAML::Node& saved, std::string_view type, const std::vector<std::string>& names, const std::map<std::string, std::string>& renamed) {
        if (!saved.IsMap())
            return;

        std::string place = s_LoadedField.empty() ? std::string(type) : s_LoadedField;

        for (const auto& entry : saved) {
            const std::string& name = entry.first.Scalar();
            if (std::ranges::find(names, name) != names.end() || renamed.contains(name))
                continue;

            std::string hint = names.empty() ? "" : LogStr::DidYouMean + FindClosest(name, names) + "?";
            LOG_ERR("[Storage] %s has no field \"%s\"%s%s\n", place.c_str(), name.c_str(), GetLine(entry.first).c_str(), hint.c_str());
        }
    }
}
