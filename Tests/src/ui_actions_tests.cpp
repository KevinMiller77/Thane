#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <Thane.h>
#include <Utils/FileIO.h>
#include <UI/UIActions.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    struct OwnProject {
        OwnProject() {
            AssetTypes::RegisterEngineTypes();
            AssetManager::Open(Folder.Path(), "raw");
        }

        ~OwnProject() { AssetManager::Open(Folder / "missing", "raw"); }

        Ref<ActionSet> SaveSet(const std::string& codeName, const std::vector<Action>& actions) {
            const Ref<ActionSet> set = CreateRef<ActionSet>();
            set->SetCodeName(codeName);
            for (const Action& action : actions)
                set->Add(action);
            REQUIRE(AssetManager::Save(set, "input/" + codeName + ".thebble"));

            return set;
        }

        TempFolder Folder;
    };

    const Action* FindAction(const ActionSet& set, const std::string& name) {
        const std::vector<Action>& actions = set.GetActions();
        const auto found = std::find_if(actions.begin(), actions.end(), [&](const Action& action) { return action.Name == name; });
        return found != actions.end() ? &*found : nullptr;
    }
}

TEST_SUITE("Set UI") {
    TEST_CASE("The engine has one with all actions of a menu") {
        ErrorLog log;
        const Ref<ActionSet> set = UIActions::FindSet();
        CHECK(set->GetBlocks() == ActionBlocks::SameInputs);
        CHECK(UIActions::FindSet() == set);

        const std::map<std::string, std::vector<ActionInput>> wanted = {
            { "UIMove",     { ActionInput::Axis2D(KeyCode::Up, KeyCode::Down, KeyCode::Left, KeyCode::Right), GamepadCode::DPad, GamepadCode::LeftStick } },
            { "UIAccept",   { KeyCode::Enter, GamepadCode::South } },
            { "UIBack",     { KeyCode::Escape, GamepadCode::East } },
            { "UINext",     { KeyCode::Tab, GamepadCode::RightShoulder } },
            { "UIPrevious", { GamepadCode::LeftShoulder } },
            { "UIScroll",   { GamepadCode::RightStick } }
        };
        CHECK(set->GetActions().size() == wanted.size());
        for (const auto& [name, inputs] : wanted) {
            CAPTURE(name);
            const Action* action = FindAction(*set, name);
            REQUIRE(action);
            CHECK(action->Kind == (name == "UIMove" || name == "UIScroll" ? ActionKind::Axis2D : ActionKind::Button));
            CHECK(std::equal(action->Inputs.begin(), action->Inputs.end(), inputs.begin(), inputs.end(), [](const ActionInput& one, const ActionInput& other) { return one.Codes == other.Codes; }));
        }
        CHECK(FindAction(*set, "UIMove")->When.Rule == ActionRule::Repeat);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A project's own set of that name is used instead") {
        OwnProject project;
        const Ref<ActionSet> engine = UIActions::FindSet();
        project.SaveSet("Menu", {});
        CHECK(UIActions::FindSet() == engine);

        std::vector<Action> actions = engine->GetActions();
        actions[1].Inputs = { KeyCode::Space };
        const Ref<ActionSet> own = project.SaveSet("UI", actions);

        ErrorLog log;
        const Ref<ActionSet> found = UIActions::FindSet();
        CHECK(found->GetID() == own->GetID());
        CHECK(FindAction(*found, "UIAccept")->Inputs.size() == 1);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("While a project's own set can't be read, menus keep the keys of the engine's") {
        const Ref<ActionSet> engine = UIActions::FindSet();
        OwnProject project;
        project.SaveSet("UI", engine->GetActions());
        REQUIRE(SaveFile(project.Folder / "assets/input/UI.thebble", "Thebble: 1\nType: ActionSet\nId: 11111111-2222-4333-8444-555555555555\nCodeName: UI\nTypeVersion: 1\nData:\n  Blocks: Nonsense\n"));
        AssetManager::Open(project.Folder.Path(), "raw");
        CHECK(UIActions::FindSet() == engine);
    }

    TEST_CASE("What a project's own set doesn't have, or has as another kind, is reported once") {
        OwnProject project;
        std::vector<Action> actions = UIActions::FindSet()->GetActions();
        actions[0].Kind = ActionKind::Button;
        actions[0].Inputs = { KeyCode::Up };
        actions.pop_back();
        project.SaveSet("UI", actions);

        ErrorLog log;
        UIActions::FindSet();
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("UIMove") != std::string::npos);
        CHECK(log.Errors[1].find("UIScroll") != std::string::npos);

        UIActions::FindSet();
        CHECK(log.Errors.size() == 2);
    }
}
