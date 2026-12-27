#include "TalkPlace.h"

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Storage/ChangedFields.h>
#include <Storage/FieldsYAML.h>

#include "TalkPlaceFields.h"

namespace Thane {
    Str( Levels );

    TalkPlace::TalkPlace(const TalkPlaceFields& fields) : m_Fields(CreateRef<TalkPlaceFields>(fields)) {}

    template<typename T>
    static YAML::Node SaveWithoutUsual(const T& value) {
        return FindChangedFields(SaveValue(T()), SaveValue(value)).value_or(YAML::Node(YAML::NodeType::Map));
    }

    // Most fields of a level have their usual value, so they are left out. Then a person can read it in a save
    void TalkPlace::Save(YAML::Node& data) const {
        if (IsEmpty())
            return;

        YAML::Node levels(YAML::NodeType::Sequence);
        for (const TalkPlaceLevel& level : m_Fields->Levels)
            levels.push_back(SaveWithoutUsual(level));

        data = SaveWithoutUsual(*m_Fields);
        data[Str::Levels] = levels;
    }

    void TalkPlace::Load(const YAML::Node& data) {
        TalkPlaceFields fields;
        if (!data.IsNull())
            LoadValue(data, fields);

        m_Fields = fields.Levels.empty() ? nullptr : CreateRef<TalkPlaceFields>(fields);
    }
}
