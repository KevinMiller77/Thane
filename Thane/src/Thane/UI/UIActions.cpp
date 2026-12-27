#include "UIActions.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Core/EngineAssets.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( UI );

    static constexpr char s_EngineSet[] = "input/UI.thebble";

    static const Ref<ActionSet>& GetEngineSet() {
        static const Ref<ActionSet> s_Set = [] {
            const Ref<ActionSet> loaded = AssetFile::Load<ActionSet>(std::filesystem::u8path(EngineAssets::Path(s_EngineSet)));
            return loaded ? loaded : CreateRef<ActionSet>();
        }();

        return s_Set;
    }

    static bool HasAction(const ActionSet& set, const Action& wanted) {
        const std::vector<Action>& actions = set.GetActions();
        return std::any_of(actions.begin(), actions.end(), [&](const Action& action) { return action.Name == wanted.Name && action.Kind == wanted.Kind; });
    }

    // Once for each action, because the set is asked for whenever a menu opens
    static void ReportMissingActions(const ActionSet& set) {
        static std::set<std::string> s_Reported;
        for (const Action& action : GetEngineSet()->GetActions()) {
            if (HasAction(set, action) || !s_Reported.insert(action.Name).second)
                continue;

            LOG_ERR("[UI] The project's action set %s has no %s of the kind %s, so menus don't have it. Add it, or call the set something else to use the engine's\n",
                    Str::UI, action.Name.c_str(), ActionKindNames.at(action.Kind).c_str());
        }
    }

    // The project's own set of that name, or else the engine's
    Ref<ActionSet> UIActions::FindSet() {
        const std::vector<AssetEntry> all = AssetManager::GetAll();
        const auto own = std::find_if(all.begin(), all.end(), [](const AssetEntry& entry) { return entry.Header.Type == ActionSet::TypeName && entry.Header.CodeName == Str::UI; });
        if (own == all.end())
            return GetEngineSet();

        const Ref<ActionSet> set = AssetManager::Load<ActionSet>(own->Header.ID);
        if (set->CouldNotBeLoaded())
            return GetEngineSet();

        ReportMissingActions(*set);

        return set;
    }

    // While no screen has a way back, its keys are for the game, such as Escape for a pause
    Ref<ActionSet> UIActions::FindSetWithoutBack() {
        const Ref<ActionSet> whole = FindSet(), without = CreateRef<ActionSet>();
        without->SetCodeName(whole->GetCodeName());
        without->SetBlocks(whole->GetBlocks());
        for (const Action& action : whole->GetActions()) {
            if (action.Name != Str::UIBack)
                without->Add(action);
        }

        return without;
    }
}
