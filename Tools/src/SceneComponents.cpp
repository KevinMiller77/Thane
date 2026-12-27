#include "SceneComponents.h"

#include <Core/ThaneCommon.h>

namespace Thane {
    Str( Components );
    Str( Children   );

    void VisitComponents(const YAML::Node& entities, const std::string& name, const std::function<void(const YAML::Node&)>& visit) {
        if (!entities || !entities.IsSequence())
            return;

        for (const YAML::Node& entity : entities) {
            if (!entity.IsMap())
                continue;

            const YAML::Node components = entity[Str::Components];
            if (components && components.IsMap() && components[name])
                visit(components[name]);

            VisitComponents(entity[Str::Children], name, visit);
        }
    }
}
