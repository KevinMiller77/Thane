#include "KnownVariables.h"

#include <cmath>
#include <set>

#include <Scene/Scenes.h>
#include <Tables/Tables.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_LargestExactNumber = 16777216.0f;

    static std::set<std::string> s_ReportedNames;

    // Null if it isn't listed. A game without such a table is no mistake
    const KnownVariable* KnownVariables::Find(const std::string& name) {
        const bool isListed = Tables::HasRowsOf(GetRowTypeName<KnownVariable>()) && Tables::Exists<KnownVariable>(name);
        return isListed ? &Tables::Get<KnownVariable>(name) : nullptr;
    }

    // The default if it was never set, or if it has another kind
    Variables::Value KnownVariables::GetUsableValue(const std::string& name, const Variables::Value& usual, const Variables::Value* value) {
        if (!value)
            return usual;
        if (value->index() == usual.index())
            return *value;

        const int* whole = std::get_if<int>(value);
        if (whole && std::holds_alternative<float>(usual))
            return (float)*whole;

        const float* number = std::get_if<float>(value);
        const bool hasNoFraction = number && std::trunc(*number) == *number && std::abs(*number) < s_LargestExactNumber;
        if (hasNoFraction && std::holds_alternative<int>(usual))
            return (int)*number;

        if (s_ReportedNames.insert(name).second)
            LOG_ERR("[Storage] The value %s is %s, but it is listed as %s, so files read its default\n", name.c_str(), Variables::DescribeKind(*value), Variables::DescribeKind(usual));

        return usual;
    }

    // Nothing if it isn't listed or has no default. Without a scene it is that of the active one
    std::optional<Variables::Value> KnownVariables::GetValue(const std::string& name, const std::string& scene) {
        const KnownVariable* variable = Find(name);
        if (!variable || !variable->Default)
            return std::nullopt;

        if (variable->Home.Reach == Reach::EveryScene)
            return GetUsableValue(name, *variable->Default, Storage::Get(variable->Home.Lifetime).GetValues().FindValue(name));

        const std::string& sceneName = scene.empty() ? Scenes::GetCurrentName() : scene;
        if (sceneName.empty())
            return variable->Default;

        return GetUsableValue(name, *variable->Default, Storage::GetForScene(sceneName, variable->Home.Lifetime).GetValues().FindValue(name));
    }

    void KnownVariables::Forget() {
        s_ReportedNames.clear();
    }
}
