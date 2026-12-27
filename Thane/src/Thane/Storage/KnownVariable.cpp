#include "KnownVariable.h"

#include <Core/ThaneCommon.h>
#include <Storage/FieldsYAML.h>
#include <Storage/VariablesYAML.h>

namespace Thane {
    struct KnownVariableFields {
        YAML::Node Default;
        StorageHome Home;
    };

    static std::optional<Variables::Value> ReadDefault(const YAML::Node& saved) {
        Variables::Value value;
        try {
            const bool isRead = !saved.IsNull() && YAML::convert<Variables::Value>::decode(saved, value);
            return isRead ? std::optional(value) : std::nullopt;
        } catch (const YAML::Exception&) {
            return std::nullopt;
        }
    }

    void KnownVariable::Save(YAML::Node& data) const {
        const YAML::Node usual = Default ? YAML::convert<Variables::Value>::encode(*Default) : YAML::Node();
        data = SaveValue(KnownVariableFields { usual, Home });
    }

    // Without a Default it stays listed, so that nothing else is reported about its kind or its home
    void KnownVariable::Load(const YAML::Node& data) {
        KnownVariableFields loaded { YAML::Node(), Home };
        LoadValue(data, loaded);

        Home = loaded.Home;
        Default = ReadDefault(loaded.Default);
        if (!Default)
            LOG_ERR("[Storage] %s (line %d) needs a Default such as 0, false or Open, which also says what kind it is. Until then it can't be used in files\n", s_LoadedField.c_str(), data.Mark().line + 1);
    }
}
