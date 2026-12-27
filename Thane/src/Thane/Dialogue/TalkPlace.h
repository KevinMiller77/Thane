#pragma once

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>

namespace YAML {
    class Node;
}

namespace Thane {
    struct TalkPlaceFields;

    class TalkPlace {
    public:
        TalkPlace() = default;

        bool IsEmpty() const { return !m_Fields; }

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    THANE_INTERNAL:
        explicit TalkPlace(const TalkPlaceFields& fields);

        const TalkPlaceFields& GetFields() const { return *m_Fields; }

    private:
        Ref<const TalkPlaceFields> m_Fields;
    };
}
