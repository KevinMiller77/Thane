#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Animation/AnimInstance.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Ref<AnimSet> MakeAnimSet() {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(Ref<Texture2D>(), 6);

        Ref<AnimSet> animSet = CreateRef<AnimSet>();
        for (const char* name : { "Idle", "Walk", "Hurt" })
            animSet->AddSequence(name)->SetFlipbook(book);

        return animSet;
    }

    Ref<AnimStateMachine> MakeFighter() {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeAnimSet());
        machine->AddState("Idle", "Idle");
        machine->AddState("Attack1", "Walk");
        machine->AddState("Attack2", "Walk");
        machine->AddState("Hurt", "Hurt");
        machine->AddTransition("*", "Hurt").OnTrigger("Hit");
        machine->AddTransition("Idle", "Attack1").OnTrigger("Attack");
        machine->AddTransition("Attack1", "Attack2").OnTrigger("Attack").AfterSequenceEnds();

        for (const char* state : { "Attack1", "Attack2", "Hurt" })
            machine->AddTransition(state, "Idle").AfterSequenceEnds();

        return machine;
    }

    void RunToEnd(AnimInstance& animator) { animator.Update(0.6f); }

    YAML::Node Saved(const AnimStateMachine& machine) {
        YAML::Node data;
        machine.Serialize(data);

        return YAML::Load(YAML::Dump(data));
    }
}

TEST_SUITE("AnimStateMachine") {
    TEST_CASE("Every state has a name of its own") {
        AnimStateMachine machine;
        machine.AddState("Idle", "Idle");
        machine.AddState("Idle", "Idle");
        machine.AddState("", "Idle");
        CHECK(machine.GetState(1).Name == "Idle1");
        CHECK(machine.GetState(2).Name == "State");
    }

    TEST_CASE("States follow their conditions") {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeAnimSet());
        machine->AddState("Idle", "Idle");
        machine->AddState("Walk", "Walk");
        machine->AddState("Hurt", "Hurt");
        machine->AddTransition("Idle", "Walk").When("Speed", Compare::Greater, 0.1f);
        machine->AddTransition("*", "Hurt").OnTrigger("Hit");
        machine->AddTransition("Hurt", "Idle").AfterSequenceEnds();

        AnimInstance animator(machine);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");

        animator.SetFloat("Speed", 1.0f);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Walk");

        animator.SetTrigger("Hit");
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Hurt");

        animator.SetFloat("Speed", 0.0f);
        animator.Update(0.5f);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");
    }

    TEST_CASE("A trigger counts only in a state that asks for it") {
        AnimInstance animator(MakeFighter());

        animator.JumpToState("Hurt");
        animator.SetTrigger("Attack");
        RunToEnd(animator);
        CHECK(animator.GetStateName() == "Idle");
        RunToEnd(animator);
        CHECK(animator.GetStateName() == "Idle");

        animator.SetTrigger("Attack");
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Attack1");
    }

    TEST_CASE("A trigger waits for the other conditions, and only while the state is on") {
        AnimInstance animator(MakeFighter());
        animator.JumpToState("Attack1");
        animator.SetTrigger("Attack");
        animator.Update(0.1f);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Attack1");

        SUBCASE("The combo goes on") {
            RunToEnd(animator);
            CHECK(animator.GetStateName() == "Attack2");
        }
        SUBCASE("A hit cuts it short") {
            animator.SetTrigger("Hit");
            animator.Update(0.1f);
            CHECK(animator.GetStateName() == "Hurt");
        }
        SUBCASE("The game goes to another state") {
            animator.JumpToState("Idle");
        }

        for (int i = 0; i < 3; i++)
            RunToEnd(animator);
        CHECK(animator.GetStateName() == "Idle");
    }

    TEST_CASE("A second trigger of a transition from any state doesn't start its state again") {
        AnimInstance animator(MakeFighter());
        animator.SetTrigger("Hit");
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Hurt");

        animator.SetTrigger("Hit");
        RunToEnd(animator);
        CHECK(animator.GetStateName() == "Idle");
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");
    }

    TEST_CASE("An animator without a state machine stays still") {
        AnimInstance animator { AssetRef<AnimStateMachine>() };
        animator.JumpToState("Idle");
        animator.Update(0.1f);

        CHECK(animator.GetStateName() == "");
        CHECK_FALSE(animator.GetTexture());
    }

    TEST_CASE("Saving keeps everything") {
        Ref<AnimSet> animSet = MakeAnimSet();
        AnimStateMachine machine(animSet);
        machine.AddState("Idle", "Idle");
        machine.AddState("Run", "Walk", 1.5f);
        machine.SetEntryState("Run");
        machine.AddTransition("*", "Run").When("Speed", Compare::GreaterEqual, 0.5f).WhenFalse("Tired").OnTrigger("Go").AfterSequenceEnds();
        machine.AddTransition("Run", "Idle").WhenTrue("Tired");

        YAML::Node data = Saved(machine);
        CHECK(data["AnimSet"].as<std::string>() == animSet->GetID().ToString());

        AnimStateMachine loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK(loaded.GetEntryState() == 1);
        CHECK(loaded.GetState(1).SequenceName == "Walk");
        CHECK(loaded.GetState(1).PlayRate == 1.5f);
        CHECK(loaded.GetTransitions()[0].From == AnimStateMachine::AnyState);
        CHECK(YAML::Dump(Saved(loaded)["Transitions"]) == YAML::Dump(data["Transitions"]));
    }

    TEST_CASE("A transition from a missing state never runs") {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeAnimSet());
        machine->AddState("Idle", "Idle");
        machine->AddState("Walk", "Walk");
        machine->AddTransition("Swim", "Walk");

        AnimInstance animator(machine);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");
        CHECK_FALSE(Saved(*machine)["Transitions"]);
    }

    TEST_CASE("A name that no transition asks for is reported once, with the closest one") {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeAnimSet());
        machine->AddState("Idle", "Idle");
        machine->AddState("Walk", "Walk");
        machine->AddTransition("Idle", "Walk").When("Pace", Compare::Greater, 0.1f).When("Height", Compare::Less, 1.0f).OnTrigger("Leap");
        WarningLog log;
        AnimInstance animator(machine);
        AnimInstance other(machine);

        animator.SetFloat("Pace", 1.0f);
        CHECK(log.Warnings.empty());

        for (int frame = 0; frame < 3; frame++) {
            animator.SetFloat("Pcae", 1.0f);
            other.SetFloat("Pcae", 1.0f);
            animator.Update(0.1f);
        }
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("asks for a Float named Pcae. Did you mean Pace?") != std::string::npos);

        animator.SetBool("Leap", true);
        REQUIRE(log.Warnings.size() == 2);
        CHECK(log.Warnings[1].find("asks for a Bool named Leap\n") != std::string::npos);

        animator.SetTrigger("leap");
        REQUIRE(log.Warnings.size() == 3);
        CHECK(log.Warnings[2].find("Did you mean Leap?") != std::string::npos);

        Ref<AnimStateMachine> chest = CreateRef<AnimStateMachine>(MakeAnimSet());
        chest->AddState("Idle", "Idle");
        AnimInstance(chest).SetFloat("Pcae", 1.0f);
        CHECK(log.Warnings.size() == 4);
    }

    TEST_CASE("A wrong entry state is an error, and the one before stays") {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeAnimSet());
        machine->AddState("Idle", "Idle");
        machine->AddState("Walk", "Walk");
        machine->SetEntryState("Walk");
        ErrorLog log;
        machine->SetEntryState("Idel");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Did you mean Idle?") != std::string::npos);
        CHECK(AnimInstance(machine).GetStateName() == "Walk");

        AnimInstance(machine).JumpToState("walks");
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[1].find("Did you mean Walk?") != std::string::npos);
    }

    TEST_CASE("A notify at a frame that no direction has is reported once") {
        Ref<Flipbook> shortBook = CreateRef<Flipbook>(), longBook = CreateRef<Flipbook>();
        shortBook->AddFrame(Ref<Texture2D>());
        for (int i = 0; i < 3; i++)
            longBook->AddFrame(Ref<Texture2D>());
        Ref<AnimSequence> swing = CreateRef<AnimSequence>(2);
        swing->SetDirection(0.0f, shortBook);
        swing->SetDirection(180.0f, longBook);
        swing->AddNotify(2, "HitsLast");
        swing->AddNotify(3, "HitsAfterLast");

        WarningLog log;
        AnimInstance animator(CreateRef<AnimStateMachine>());
        animator.SetFacingAngle(0.0f);
        animator.PlayOverride(swing);
        animator.PlayOverride(swing);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("the notify HitsAfterLast at frame 3, but only 3 frames") != std::string::npos);

        Ref<AnimSequence> stab = CreateRef<AnimSequence>(1);
        stab->SetDirection(0.0f, shortBook);
        stab->AddNotify(3, "HitsAfterLast");
        animator.PlayOverride(stab);
        CHECK(log.Warnings.size() == 2);
    }

    TEST_CASE("Files that name missing things are refused") {
        AnimStateMachine machine(MakeAnimSet());
        machine.AddState("Idle", "Idle");
        machine.AddTransition("*", "Idle").When("Speed", Compare::Less, 1.0f);
        YAML::Node data = Saved(machine);

        SUBCASE("Entry state") { data["EntryState"] = "Swim"; }
        SUBCASE("From") { data["Transitions"][0]["From"] = "Swim"; }
        SUBCASE("To") { data["Transitions"][0]["To"] = "Swim"; }
        SUBCASE("Condition type") { data["Transitions"][0]["Conditions"][0]["Type"] = "Maybe"; }
        SUBCASE("Comparison") { data["Transitions"][0]["Conditions"][0]["Compare"] = "~"; }

        CHECK_FALSE(AnimStateMachine().Deserialize(data, 1));
    }
}
