#include <doctest/doctest.h>

#include <Actions/Actions.h>
#include <Actions/ActionStack.h>
#include <Core/ThaneCommon.h>

#include "error_log.h"

using namespace Thane;

namespace {
    Str( World );
    Str( Boat  );
    Str( Pause );
    Str( Talk  );

    const Vec2f s_Down = { 1.0f, 0.0f };
    const Vec2f s_Up = { 0.0f, 0.0f };

    Ref<ActionSet> MakeSet(const std::string& name, KeyCode key) {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->SetCodeName(name);
        set->Add({ name, { key } });

        return set;
    }

    struct Stack {
        Stack() { Actions.Push(WorldSet); }

        bool Counts(const std::string& action, KeyCode key) {
            Actions.SetInput(key, s_Down);
            bool isHeld = Actions.Find(action) && Actions.Find(action)->Value != s_Up;
            Actions.SetInput(key, s_Up);

            return isHeld;
        }

        Ref<ActionSet> WorldSet = MakeSet(Str::World, KeyCode::W);
        Ref<ActionSet> BoatSet = MakeSet(Str::Boat, KeyCode::B);
        Ref<ActionSet> PauseSet = MakeSet(Str::Pause, KeyCode::W);

        int Exploring = 0;
        int Paused = 0;
        ActionStack Actions;
    };
}

TEST_SUITE("Action groups") {
    TEST_CASE("A group blocks what is below as it says, also without a set") {
        for (auto [blocks, worldCounts] : { std::pair(ActionBlocks::Everything, false), std::pair(ActionBlocks::SameInputs, true), std::pair(ActionBlocks::Nothing, true) }) {
            Stack stack;
            stack.Actions.AddGroup(&stack.Paused, blocks, {});
            CHECK(stack.Counts(Str::World, KeyCode::W) == worldCounts);
        }
    }

    TEST_CASE("A group that blocks the same inputs does so for sets that block nothing") {
        Stack stack;
        stack.PauseSet->SetBlocks(ActionBlocks::Nothing);
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::SameInputs, { stack.PauseSet });
        CHECK(stack.Counts(Str::Pause, KeyCode::W));
        CHECK_FALSE(stack.Counts(Str::World, KeyCode::W));

        stack.Actions.RemoveGroup(&stack.Paused);
        CHECK(stack.Counts(Str::World, KeyCode::W));
        CHECK_FALSE(stack.Actions.Find(Str::Pause));
    }

    TEST_CASE("A set belongs to the highest group when it is pushed, and goes with it") {
        Stack stack;
        stack.Actions.AddGroup(&stack.Exploring, ActionBlocks::Nothing, {});
        stack.Actions.Push(stack.BoatSet);
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::Everything, { stack.PauseSet });
        CHECK_FALSE(stack.Counts(Str::Boat, KeyCode::B));

        stack.Actions.RemoveGroup(&stack.Paused);
        CHECK(stack.Counts(Str::Boat, KeyCode::B));

        stack.Actions.RemoveGroup(&stack.Exploring);
        CHECK_FALSE(stack.Actions.Find(Str::Boat));
        CHECK(stack.Counts(Str::World, KeyCode::W));
    }

    TEST_CASE("A set below can be swapped, and stays below") {
        Stack stack;
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::Everything, { stack.PauseSet });
        stack.Actions.Swap(stack.WorldSet, stack.BoatSet);
        CHECK_FALSE(stack.Counts(Str::Boat, KeyCode::B));
        CHECK(stack.Counts(Str::Pause, KeyCode::W));

        stack.Actions.RemoveGroup(&stack.Paused);
        CHECK(stack.Counts(Str::Boat, KeyCode::B));
        CHECK_FALSE(stack.Actions.Find(Str::World));
    }

    TEST_CASE("Two groups can have the same set, and one goes without the other") {
        Stack stack;
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::Everything, { stack.WorldSet });
        CHECK(stack.Counts(Str::World, KeyCode::W));

        stack.Actions.RemoveGroup(&stack.Paused);
        CHECK(stack.Counts(Str::World, KeyCode::W));
    }

    TEST_CASE("A group is replaced in its place") {
        Stack stack;
        int talking = 0;
        stack.Actions.AddGroup(&stack.Exploring, ActionBlocks::Everything, { stack.BoatSet });
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::SameInputs, { stack.PauseSet });
        stack.Actions.ReplaceGroup(&stack.Exploring, &talking, ActionBlocks::Nothing, { MakeSet(Str::Talk, KeyCode::W) });
        CHECK_FALSE(stack.Actions.Find(Str::Boat));
        CHECK_FALSE(stack.Counts(Str::Talk, KeyCode::W));
        CHECK(stack.Counts(Str::Pause, KeyCode::W));

        stack.Actions.RemoveGroup(&stack.Paused);
        CHECK(stack.Counts(Str::Talk, KeyCode::W));

        stack.Actions.ReplaceGroup(&talking, &stack.Exploring, ActionBlocks::Nothing, {});
        CHECK(stack.Counts(Str::World, KeyCode::W));
    }

    TEST_CASE("A set can come into a group later, over or under the others, and leaves it alone") {
        for (bool goesOnTop : { true, false }) {
            Stack stack;
            const Ref<ActionSet> talk = MakeSet(Str::Talk, KeyCode::W);
            stack.Actions.AddGroup(&stack.Exploring, ActionBlocks::Nothing, { stack.PauseSet });
            stack.Actions.AddGroup(&stack.Paused, ActionBlocks::Nothing, { stack.BoatSet });
            stack.Actions.AddToGroup(&stack.Exploring, talk, goesOnTop);
            CHECK(stack.Counts(Str::Talk, KeyCode::W) == goesOnTop);
            CHECK(stack.Counts(Str::Pause, KeyCode::W) == !goesOnTop);

            stack.Actions.RemoveFromGroup(&stack.Paused, talk);
            CHECK(stack.Actions.Find(Str::Talk));
            stack.Actions.RemoveFromGroup(&stack.Exploring, talk);
            CHECK_FALSE(stack.Actions.Find(Str::Talk));
            CHECK(stack.Counts(Str::Pause, KeyCode::W));
            CHECK(stack.Counts(Str::Boat, KeyCode::B));

            stack.Actions.AddToGroup(&stack.Exploring, talk, goesOnTop);
            stack.Actions.RemoveGroup(&stack.Exploring);
            CHECK_FALSE(stack.Actions.Find(Str::Talk));
        }
    }

    TEST_CASE("Of a set that comes later, one of the same group that blocks everything hides only the inputs it uses itself") {
        Stack stack;
        const Ref<ActionSet> talk = MakeSet(Str::Talk, KeyCode::T);
        talk->Add({ "Answer", { KeyCode::B } });
        stack.BoatSet->SetBlocks(ActionBlocks::Everything);
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::Everything, { stack.BoatSet });
        stack.Actions.AddToGroup(&stack.Paused, talk, false);
        CHECK(stack.Counts(Str::Talk, KeyCode::T));
        CHECK(stack.Counts(Str::Boat, KeyCode::B));
        CHECK_FALSE(stack.Counts("Answer", KeyCode::B));
        CHECK_FALSE(stack.Counts(Str::World, KeyCode::W));

        stack.Actions.AddGroup(&stack.Exploring, ActionBlocks::Nothing, { MakeSet(Str::Pause, KeyCode::P) });
        CHECK(stack.Counts(Str::Talk, KeyCode::T));
        stack.PauseSet->SetBlocks(ActionBlocks::Everything);
        stack.Actions.Push(stack.PauseSet);
        CHECK_FALSE(stack.Counts(Str::Talk, KeyCode::T));
    }

    TEST_CASE("A group that has the same set itself keeps its own when the added one goes") {
        Stack stack;
        const Ref<ActionSet> talk = MakeSet(Str::Talk, KeyCode::W);
        stack.Actions.AddGroup(&stack.Paused, ActionBlocks::Nothing, { talk, stack.PauseSet });
        stack.Actions.AddToGroup(&stack.Paused, talk, true);
        CHECK(stack.Counts(Str::Talk, KeyCode::W));
        stack.Actions.RemoveFromGroup(&stack.Paused, talk);
        CHECK(stack.Counts(Str::Pause, KeyCode::W));
        CHECK(stack.Actions.Find(Str::Talk));
    }

    TEST_CASE("What is held when a set comes into a group counts there only after it was let go") {
        Stack stack;
        const Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->Add({ "Go", ActionKind::Axis2D, { GamepadCode::LeftStick, ActionInput::Axis2D(KeyCode::Up, KeyCode::Down, KeyCode::Left, KeyCode::Right) } });
        stack.Actions.SetInput(GamepadCode::LeftStick, { 0.0f, -1.0f });
        stack.Actions.AddToGroup(nullptr, menu, true);
        CHECK(stack.Actions.Find("Go")->Value == s_Up);

        stack.Actions.SetInput(GamepadCode::LeftStick, { 0.5f, -0.5f });
        CHECK(stack.Actions.Find("Go")->Value == s_Up);
        stack.Actions.SetInput(KeyCode::Right, s_Down);
        CHECK(stack.Actions.Find("Go")->Value == Vec2f(1.0f, 0.0f));
        stack.Actions.SetInput(KeyCode::Right, s_Up);

        SUBCASE("Let go") { stack.Actions.SetInput(GamepadCode::LeftStick, s_Up); }
        SUBCASE("All is let go") { stack.Actions.ReleaseInputs(); }
        stack.Actions.SetInput(GamepadCode::LeftStick, { 0.0f, -1.0f });
        CHECK(stack.Actions.Find("Go")->Value == Vec2f(0.0f, -1.0f));
    }

    TEST_CASE("A set that is null is left out of its group, with an error") {
        Actions::Reset();
        int exploring = 0, talking = 0;

        ErrorLog log;
        Actions::AddGroup(&exploring, ActionBlocks::Nothing, { nullptr, MakeSet(Str::World, KeyCode::W) });
        Actions::ReplaceGroup(&exploring, &talking, ActionBlocks::Nothing, { nullptr });
        Actions::Update(0.1f);
        CHECK(log.Errors.size() == 2);

        Actions::Reset();
    }
}
