#include "KnownVariables.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <Events/Events.h>
#include <Scene/Scenes.h>
#include <Tables/Tables.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_LargestExactNumber = 16777216.0f;

    static bool s_IsReplacing = false;

    struct ReplacingScope {
        ReplacingScope() { s_IsReplacing = true; }
        ~ReplacingScope() { s_IsReplacing = false; }
    };

    static std::set<std::string> s_ReportedNames;
    static std::set<std::string> s_NamesAwayFromHome;
    static std::set<std::string> s_OldNames;
    static std::set<std::string> s_NamesWithoutScene;

    // A game without such a table is no mistake
    bool KnownVariables::HasList() {
        return Tables::HasRowsOf(GetRowTypeName<KnownVariable>());
    }

    // Without a value if it has no usable default
    std::map<std::string, std::optional<Variables::Value>> KnownVariables::GetDefaults() {
        std::map<std::string, std::optional<Variables::Value>> defaults;
        if (!HasList())
            return defaults;

        for (const auto& [name, variable] : Tables::GetAll<KnownVariable>())
            defaults[name] = variable.Default;

        return defaults;
    }

    // Null if it isn't listed. An old name finds it too, but has a value of its own
    const KnownVariable* KnownVariables::Find(const std::string& name) {
        const std::string* newName = HasList() ? Tables::FindCurrentID<KnownVariable>(name) : nullptr;
        if (!newName)
            return nullptr;

        if (*newName != name && s_OldNames.insert(name).second)
            LOG_WRN("[Storage] The value %s is called %s now. Use the new name, because what is set by the old one isn't found by it\n", name.c_str(), newName->c_str());

        return &Tables::Get<KnownVariable>(name);
    }

    // Nothing if it has another kind. Only 5 counts as 5.0, and the other way round
    std::optional<Variables::Value> KnownVariables::ConvertToKind(const Variables::Value& value, const Variables::Value& usual) {
        if (value.index() == usual.index())
            return value;

        const int* whole = std::get_if<int>(&value);
        if (whole && std::holds_alternative<float>(usual))
            return (float)*whole;

        const float* number = std::get_if<float>(&value);
        const bool hasNoFraction = number && std::trunc(*number) == *number && std::abs(*number) < s_LargestExactNumber;
        if (hasNoFraction && std::holds_alternative<int>(usual))
            return (int)*number;

        return std::nullopt;
    }

    // The default if it was never set, or if it has another kind
    Variables::Value KnownVariables::GetUsableValue(const std::string& name, const Variables::Value& usual, const Variables::Value* value) {
        if (!value)
            return usual;
        if (const std::optional<Variables::Value> converted = ConvertToKind(*value, usual))
            return *converted;

        if (s_ReportedNames.insert(name).second)
            LOG_ERR("[Storage] The value %s is %s, but it is listed as %s, so files read its default\n", name.c_str(), Variables::DescribeKind(*value), Variables::DescribeKind(usual));

        return usual;
    }

    // Without a scene it is that of the active one. Null if there is none
    Variables* KnownVariables::FindHome(const KnownVariable& variable, const std::string& scene) {
        if (variable.Home.Reach == Reach::EveryScene)
            return &Storage::Get(variable.Home.Lifetime).GetValues();

        const std::string& sceneName = scene.empty() ? Scenes::GetCurrentName() : scene;
        return sceneName.empty() ? nullptr : &Storage::GetForScene(sceneName, variable.Home.Lifetime).GetValues();
    }

    // Nothing if it isn't listed or has no default. Without a scene it is that of the active one
    std::optional<Variables::Value> KnownVariables::GetValue(const std::string& name, const std::string& scene) {
        const KnownVariable* variable = Find(name);
        if (!variable || !variable->Default)
            return std::nullopt;

        const Variables* home = FindHome(*variable, scene);
        return home ? GetUsableValue(name, *variable->Default, home->FindValue(name)) : variable->Default;
    }

    // Does nothing if it isn't listed, or if the value has another kind. Who loaded the file has reported that
    void KnownVariables::SetValue(const std::string& name, const std::string& scene, const Variables::Value& value) {
        const KnownVariable* variable = Find(name);
        const std::optional<Variables::Value> converted = variable && variable->Default ? ConvertToKind(value, *variable->Default) : std::nullopt;
        if (!converted)
            return;

        if (Variables* home = FindHome(*variable, scene))
            home->Set(name, *converted);
        else if (s_NamesWithoutScene.insert(name).second)
            LOG_WRN("[Storage] %s belongs to a scene, but none is active, so it isn't set\n", name.c_str());
    }

    void KnownVariables::AddToValue(const std::string& name, const std::string& scene, const Variables::Value& amount) {
        const std::optional<Variables::Value> value = GetValue(name, scene);
        const std::optional<Variables::Value> converted = value ? ConvertToKind(amount, *value) : std::nullopt;
        if (const std::optional<Variables::Value> sum = converted ? Variables::AddUp(*value, *converted) : std::nullopt)
            SetValue(name, scene, *sum);
    }

    static std::string DescribeHome(const StorageHome& home) {
        return GetEnumNames<Reach>().at(home.Reach) + " " + GetEnumNames<Lifetime>().at(home.Lifetime);
    }

    static void WarnAboutHome(const std::string& name, const StorageHome& home, const StorageHome& listed) {
        if (s_NamesAwayFromHome.insert(name).second)
            LOG_WRN("[Storage] The value %s is in %s, but it is listed in %s. Files read only that one\n", name.c_str(), DescribeHome(home).c_str(), DescribeHome(listed).c_str());
    }

    // The scene is empty for a storage of every scene
    void KnownVariables::OnChange(const StorageHome& home, const std::string& scene, const std::string& name, const Variables::Value* before, const Variables::Value* now) {
        const KnownVariable* variable = Find(name);
        if (!variable || !variable->Default)
            return;

        if (home != variable->Home) {
            if (now)
                WarnAboutHome(name, home, variable->Home);

            return;
        }

        const bool isSame = GetUsableValue(name, *variable->Default, before) == GetUsableValue(name, *variable->Default, now);
        if (!isSame && !s_IsReplacing)
            Events::Send(VariableChanged { name, scene });
    }

    // Of a save that was made before one got another name. If several of its names have a value, the newest name counts
    void KnownVariables::UseNewNames(Variables& loaded) {
        if (loaded.IsEmpty() || !HasList())
            return;

        std::vector<std::string> names = loaded.GetNames();
        std::stable_sort(names.begin(), names.end(), [](const std::string& one, const std::string& other) {
            return Tables::CountRenames(GetRowTypeName<KnownVariable>(), one) < Tables::CountRenames(GetRowTypeName<KnownVariable>(), other);
        });

        for (const std::string& name : names) {
            const std::string* newName = Tables::FindCurrentID<KnownVariable>(name);
            if (!newName || *newName == name)
                continue;

            if (!loaded.Has(*newName))
                loaded.Set(*newName, *loaded.FindValue(name));
            loaded.Remove(name);
        }
    }

    // Such as those of a save that was made before the home of one was changed
    void KnownVariables::WarnAboutLoaded(const StorageHome& home, const Variables& values) {
        if (values.IsEmpty() || !HasList())
            return;

        for (const auto& [name, variable] : Tables::GetAll<KnownVariable>()) {
            if (variable.Default && home != variable.Home && values.FindValue(name))
                WarnAboutHome(name, home, variable.Home);
        }
    }

    // By name and scene. Those that have their default are left out, because a scene without a storage has it too
    KnownVariables::ChangedValues KnownVariables::GetChangedValues() {
        ChangedValues changed;
        if (!HasList())
            return changed;

        for (const auto& [name, variable] : Tables::GetAll<KnownVariable>()) {
            if (!variable.Default)
                continue;

            const auto addIfChanged = [&](const std::string& sceneName, Storage& storage) {
                const Variables::Value value = GetUsableValue(name, *variable.Default, storage.GetValues().FindValue(name));
                if (value != *variable.Default)
                    changed[{ name, sceneName }] = value;
            };

            if (variable.Home.Reach == Reach::EveryScene) {
                addIfChanged("", Storage::Get(variable.Home.Lifetime));
                continue;
            }

            for (const std::string& sceneName : Storage::GetSceneNames(variable.Home.Lifetime))
                addIfChanged(sceneName, Storage::GetForScene(sceneName, variable.Home.Lifetime));
        }

        return changed;
    }

    // By name, and then by scene
    std::set<std::pair<std::string, std::string>> KnownVariables::FindDifferent(const ChangedValues& before, const ChangedValues& now) {
        std::set<std::pair<std::string, std::string>> different;
        for (const auto& [some, others] : { std::pair(&before, &now), std::pair(&now, &before) }) {
            for (const auto& [place, value] : *some) {
                const auto other = others->find(place);
                if (other == others->end() || other->second != value)
                    different.insert(place);
            }
        }

        return different;
    }

    // For a reset or a load, once all of it is in place. When a scene is entered, SceneEntered tells of it
    void KnownVariables::SendChangesAfter(const std::function<void()>& replace) {
        if (s_IsReplacing) {
            replace();
            return;
        }

        if (Scenes::IsEnteringScene()) {
            const ReplacingScope scope;
            replace();
            return;
        }

        const ChangedValues before = GetChangedValues();
        {
            const ReplacingScope scope;
            replace();
        }
        const ChangedValues now = GetChangedValues();

        for (const auto& [name, scene] : FindDifferent(before, now))
            Events::Send(VariableChanged { name, scene });
    }

    void KnownVariables::Forget() {
        s_ReportedNames.clear();
        s_NamesAwayFromHome.clear();
        s_OldNames.clear();
        s_NamesWithoutScene.clear();
    }
}
