#include <doctest/doctest.h>

#include <functional>
#include <optional>
#include <string>

#include <Thane.h>

#include "error_log.h"
#include "talk_box.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Cave );
    Str( Lake );

    struct BellRang {};

    class Guide : public NativeScript {
    public:
        Sequence Start(const SequenceOptions& options = {}) { return StartSequence(options); }
        Sequence StartWithTalk(const Ref<Dialogue>& dialogue, const std::function<void()>& onDone) { return StartSequence().Talk(dialogue, { .OnDone = onDone }); }
        void AddTalk(Sequence& sequence, const Ref<Dialogue>& dialogue, const std::function<void()>& onDone) { sequence.Talk(dialogue, { .OnDone = onDone }); }
    };

    class Menu : public AppState {
    public:
        Sequence Start() { return StartSequence(); }
    };

    DialogueSteps Say(const char* words) { return DialogueSteps().Say(words); }

    DialogueSteps Ask() { return Say("A").Say("Well?").Answers({ Answer("Yes").Then(Say("Good")) }).Say("B"); }

    Ref<Dialogue> Make(const DialogueSteps& start) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->SetCodeName("Smith");
        dialogue->AddPart("Start") = start;
        return dialogue;
    }

    struct Game {
        TalkBox Box;
        std::optional<DialogueSent> Walk;

        Listener OnSent = Events::Listen<DialogueSent>([this](const DialogueSent& sent) {
            if (sent.Is("Walk"))
                Walk = sent;
        });

        Game() {
            Scenes::Use({ { Str::Cave, [](Scene&) {} }, { Str::Lake, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
            Scenes::Start();
            Scenes::ApplySwitch();
        }

        ~Game() {
            AppStates::Shutdown();
            Dialogues::Shutdown();
            Scenes::Shutdown();
            Storage::Shutdown();
        }

        std::function<void()> Note(const std::string& word) {
            return [this, word] { Box.Heard += word + " "; };
        }

        std::string RunFrame(float seconds = 0.25f) {
            Box.Heard.clear();
            RunAppFrame(seconds, seconds, 1, [](float) {});
            return Box.Heard;
        }

        static Sequence Start() { return Scenes::GetCurrent()->StartSequence(); }

        static ScriptHandle<Guide> AddGuide() {
            Entity entity = Scenes::GetCurrent()->CreateEntity("Guide");
            entity.AddComponent<NativeScriptComponent>().Bind<Guide>();
            RunAppFrame(0.0f, 0.25f, 1, [](float) {});
            return entity.GetScript<Guide>();
        }
    };
}

TEST_SUITE("Talk in a sequence") {
    TEST_CASE("Its first line comes in the frame of its turn, and the next step after its end") {
        Game game;
        const Sequence intro = game.Start().Do(game.Note("a")).Talk(Make(Say("Hi").Say("Bye").Seconds(0.5f))).Wait(0.25f).Do(game.Note("b"));
        CHECK(game.RunFrame() == "a start Hi ");
        CHECK(intro.GetStep() == 2);
        CHECK(game.RunFrame().empty());

        CHECK(game.Box.Last.NextLine());
        CHECK(game.RunFrame() == "Bye ");
        CHECK(game.RunFrame().empty());
        CHECK(game.RunFrame() == "end ");
        CHECK(game.RunFrame() == "b ");
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("Skipped, a talk without answers runs to its end, and all behind it is skipped too") {
        Game game;
        Sequence intro = game.Start();

        SUBCASE("While it is said") {
            intro.Talk(Make(Say("Hi").Say("Bye"))).Wait(5.0f).Do(game.Note("b"));
            CHECK(game.RunFrame() == "start Hi ");
            intro.Finish();
            CHECK(intro.IsRunning());
            CHECK(game.RunFrame() == "end ");
        }

        SUBCASE("Before it began") {
            intro.Do(game.Note("a")).Talk(Make(Say("Hi"))).Wait(5.0f).Do(game.Note("b"));
            intro.Finish();
            CHECK(game.Box.Heard == "a ");
            CHECK(game.RunFrame() == "start end ");
        }

        SUBCASE("By a step before it") {
            intro.Do([&] { intro.Finish(); }).Talk(Make(Say("Hi"))).Wait(5.0f).Do(game.Note("b"));
            CHECK(game.RunFrame() == "start end ");
        }

        CHECK(game.RunFrame() == "b ");
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("With answers it waits there, and what is behind them is played, or skipped once more") {
        Game game;
        Sequence intro = game.Start().Talk(Make(Ask())).Wait(0.5f).Do(game.Note("b"));
        game.RunFrame();
        intro.Finish();
        CHECK(game.RunFrame() == "Well? ?Yes ");
        CHECK(game.RunFrame().empty());
        CHECK(intro.GetStep() == 1);

        CHECK(game.Box.Last.Pick(0));
        CHECK(game.RunFrame() == "Good ");

        SUBCASE("Played") {
            CHECK(game.Box.Last.NextLine());
            CHECK(game.RunFrame() == "B ");
            CHECK(game.Box.Last.NextLine());
            CHECK(game.RunFrame() == "end ");
            CHECK(game.RunFrame().empty());
            CHECK(game.RunFrame() == "b ");
        }

        SUBCASE("The player skips only the talk") {
            CHECK(game.Box.Last.Skip());
            CHECK(game.RunFrame() == "end ");
            CHECK(game.RunFrame().empty());
            CHECK(game.RunFrame() == "b ");
        }

        SUBCASE("Skipped once more") {
            intro.Finish();
            CHECK(game.RunFrame() == "end ");
            CHECK(game.RunFrame() == "b ");
        }

        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("Skipped at its answers it goes nowhere") {
        Game game;
        Sequence intro = game.Start().Talk(Make(Say("Well?").Answers({ Answer("Yes") }))).Wait(0.25f).Do(game.Note("b"));
        CHECK(game.RunFrame() == "start Well? ?Yes ");
        intro.Finish();
        CHECK(game.RunFrame().empty());
        CHECK(game.Box.Last.Pick(0));
        CHECK(game.RunFrame() == "end ");
        CHECK(game.RunFrame() == "b ");
    }

    TEST_CASE("A message that waits is waited for, and then the rest is skipped") {
        Game game;
        Sequence intro = game.Start().Talk(Make(Say("Hi").Step().SendAndWait("Walk").Say("Here"))).Wait(5.0f).Do(game.Note("b"));
        game.RunFrame();
        intro.Finish();
        CHECK(game.RunFrame().empty());
        CHECK(game.Walk->IsSkipping);
        CHECK(game.RunFrame().empty());
        CHECK(intro.IsRunning());

        CHECK(game.Walk->Done());
        CHECK(game.RunFrame() == "end ");
        CHECK(game.RunFrame() == "b ");
    }

    TEST_CASE("With Stop the talk ends when the sequence is skipped") {
        Game game;
        const TalkOptions stops { .WhenSkipped = TalkSkip::Stop };
        Sequence intro = game.Start().Talk(Make(Ask()), stops).Wait(5.0f).Do(game.Note("b")).Talk(Make(Ask()), stops).Do(game.Note("c"));
        game.RunFrame();
        game.Box.Heard.clear();
        intro.Finish();
        CHECK(game.Box.Heard == "stopped b c ");
        CHECK_FALSE(intro.IsRunning());
        CHECK(game.RunFrame().empty());
    }

    TEST_CASE("Stopping the sequence stops the talk, and a stopped talk lets the sequence go on") {
        Game game;
        Sequence intro = game.Start().Talk(Make(Ask())).Do(game.Note("b"));
        game.RunFrame();

        SUBCASE("The sequence") {
            intro.Stop();
            CHECK_FALSE(game.Box.Last.IsRunning());
            CHECK(game.RunFrame() == "stopped ");
        }

        SUBCASE("The talk") {
            game.Box.Last.Stop();
            CHECK(game.RunFrame() == "b ");
        }

        CHECK_FALSE(intro.IsRunning());
        CHECK(game.RunFrame().empty());
    }

    TEST_CASE("In a paused scene the player answers too, and what is behind the answers is played after the pause") {
        Game game;
        Sequence intro = game.Start().Talk(Make(Say("A").Say("Well?").Answers({ Answer("Yes") }))).Wait(5.0f).Do(game.Note("b"));
        game.RunFrame();
        Scenes::SetPaused(true);
        intro.Finish();
        CHECK(game.RunFrame() == "Well? ?Yes ");

        SUBCASE("Played") {
            CHECK(game.Box.Last.Pick(0));
            CHECK(game.RunFrame() == "end ");
            Scenes::SetPaused(false);
            for (int i = 0; i < 3; i++)
                CHECK(game.RunFrame().empty());
            CHECK(intro.GetStep() == 2);
        }

        SUBCASE("Skipped once more") {
            CHECK(game.Box.Last.Pick(0));
            intro.Finish();
            CHECK(game.RunFrame() == "end ");
            Scenes::SetPaused(false);
            CHECK(game.RunFrame() == "b ");
            CHECK_FALSE(intro.IsRunning());
        }

        Scenes::SetPaused(false);
    }

    TEST_CASE("At the answers the speed is what it would be if the player had watched, whenever they skipped") {
        for (bool isTogether : { false, true }) {
            for (bool isSkippedInTalk : { false, true }) {
                CAPTURE(isTogether);
                CAPTURE(isSkippedInTalk);
                Game game;
                const Scene& scene = *Scenes::GetCurrent();
                Sequence intro = game.Start().Wait(0.5f).ChangeSpeed(0.25f, { .Seconds = 9.0f });
                if (isTogether)
                    intro.Together([](Sequence& all) { all.ChangeSpeed(0.5f).Wait(0.0f); });
                else
                    intro.ChangeSpeed(0.5f);
                intro.Talk(Make(Ask())).Do(game.Note("b"));

                game.RunFrame();
                if (isSkippedInTalk) {
                    for (int i = 0; i < 60 && intro.GetStep() < 4; i++)
                        game.RunFrame(1.0f);
                    REQUIRE(intro.GetStep() == 4);
                }
                intro.Finish();
                CHECK(game.RunFrame().find("Well?") != std::string::npos);
                CHECK(scene.GetSpeed() == 0.5f);

                CHECK(game.Box.Last.Pick(0));
                CHECK(game.Box.Last.Skip());
                for (int i = 0; i < 4 && intro.IsRunning(); i++)
                    game.RunFrame();
                CHECK_FALSE(intro.IsRunning());
                CHECK(scene.GetSpeed() == 1.0f);
            }
        }
    }

    TEST_CASE("In a Together the others are done, and only the answers are waited for") {
        Game game;
        int asked = 0;
        Sequence intro = game.Start()
            .Together([&](Sequence& all) {
                all.Wait(5.0f);
                all.Talk(Make(Ask()));
                all.Until([&] { asked++; return false; });
                all.Do(game.Note("a"));
            })
            .Wait(0.25f).Do(game.Note("b"));
        CHECK(game.RunFrame() == "a start A ");
        const int askedBefore = asked;
        intro.Finish();
        CHECK(game.RunFrame() == "Well? ?Yes ");
        CHECK(game.RunFrame().empty());
        CHECK(asked == askedBefore);
        CHECK(game.Box.Last.Pick(0));
        CHECK(game.RunFrame() == "Good ");

        SUBCASE("Played") {
            CHECK(game.Box.Last.Skip());
            CHECK(game.RunFrame() == "end ");
            CHECK(game.RunFrame() == "b ");
        }

        SUBCASE("Skipped once more") {
            intro.Finish();
            CHECK(game.RunFrame() == "end ");
            CHECK(game.RunFrame() == "b ");
        }

        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("In a Together inside another, what ends at an unknown time leaves nothing of that frame to what follows") {
        for (bool isNested : { false, true }) {
            CAPTURE(isNested);
            Game game;
            const auto addSteps = [](Sequence& all) { all.UntilEvent<BellRang>().Talk(Make(Say("Hi"))); };
            game.Start()
                .Together([&](Sequence& all) {
                    if (isNested)
                        all.Together(addSteps);
                    else
                        addSteps(all);
                    all.Wait(0.25f);
                })
                .Wait(0.5f)
                .Do(game.Note("b"));
            CHECK(game.RunFrame(0.125f) == "start Hi ");

            Scenes::GetCurrent()->After(0.5f, [&] { game.Box.Last.Stop(); });
            game.Box.Heard.clear();
            RunAppFrame(1.0f, 1.0f, 1, [](float) { Events::Send(BellRang()); });
            CHECK(game.Box.Heard.find("b") == std::string::npos);
            CHECK(game.RunFrame().find("b") == std::string::npos);
            CHECK(game.RunFrame().find("b") != std::string::npos);
        }
    }

    TEST_CASE("With Repeat it comes again in each round") {
        Game game;
        const Sequence twice = game.Start().Talk(Make(Say("Hi").Seconds(0.25f))).Repeat(2).Do(game.Note("b"));
        std::string heard;
        for (int i = 0; i < 6; i++)
            heard += game.RunFrame();

        CHECK(heard == "start Hi end start Hi end b ");
        CHECK_FALSE(twice.IsRunning());
    }

    TEST_CASE("It has the owner of the sequence, and its time") {
        Game game;

        SUBCASE("A script that goes") {
            const ScriptHandle<Guide> guide = game.AddGuide();
            guide->Start().Talk(Make(Say("Hi"))).Do(game.Note("b"));
            CHECK(game.RunFrame() == "start Hi ");
            Scenes::GetCurrent()->RemoveEntity(Scenes::GetCurrent()->FindEntity("Guide"));
            CHECK(game.RunFrame() == "stopped ");
        }

        SUBCASE("The scene that is left") {
            game.Start().Talk(Make(Say("Hi"))).Do(game.Note("b"));
            CHECK(game.RunFrame() == "start Hi ");
            Scenes::Switch(Str::Lake);
            game.RunFrame();
            CHECK(game.RunFrame() == "stopped ");
        }

        SUBCASE("A state over a scene that stands still") {
            const Ref<Menu> menu = CreateRef<Menu>();
            AppStates::Push(menu);
            game.RunFrame();
            Scenes::GetCurrent()->ChangeSpeed(0.0f);
            menu->Start().Talk(Make(Say("Hi").Seconds(0.25f))).Do(game.Note("b"));
            game.Start().Talk(Make(Say("Still").Seconds(0.25f)));
            CHECK(game.RunFrame() == "start Still start Hi ");
            CHECK(game.RunFrame() == "end ");
            CHECK(game.RunFrame() == "b ");
        }

        SUBCASE("With the app's time") {
            Scenes::GetCurrent()->ChangeSpeed(0.0f);
            Scenes::GetCurrent()->StartSequence({ .UsesAppTime = true }).Talk(Make(Say("Hi").Seconds(0.25f)));
            CHECK(game.RunFrame() == "start Hi ");
            CHECK(game.RunFrame() == "end ");
        }
    }

    TEST_CASE("OnDone belongs to the script that gave it") {
        Game game;
        const ScriptHandle<Guide> guide = game.AddGuide();
        guide->StartWithTalk(Make(Say("Hi").Seconds(0.25f)), game.Note("done"));
        game.RunFrame();
        CHECK(game.RunFrame() == "end done ");

        Sequence ofScene = game.Start().Wait(0.5f);
        guide->AddTalk(ofScene, Make(Say("Ho")), game.Note("done"));
        ofScene.Do(game.Note("b"));
        game.RunFrame();
        Scenes::GetCurrent()->RemoveEntity(Scenes::GetCurrent()->FindEntity("Guide"));
        const WarningLog log;
        CHECK(game.RunFrame().empty());
        CHECK_FALSE(ofScene.IsRunning());
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("ends at step 2 of 3, Talk, because the script that gave its function is gone") != std::string::npos);
    }

    TEST_CASE("When OnDone removes its own script, the steps behind the talk still come") {
        Game game;
        const ScriptHandle<Guide> guide = game.AddGuide();
        Sequence ofScene = game.Start();
        guide->AddTalk(ofScene, Make(Say("Hi").Seconds(0.25f)), [] { Scenes::GetCurrent()->RemoveEntity(Scenes::GetCurrent()->FindEntity("Guide")); });
        ofScene.Do(game.Note("b"));

        const WarningLog log;
        CHECK(game.RunFrame() == "start Hi ");
        CHECK(game.RunFrame() == "end ");
        CHECK_FALSE(Scenes::GetCurrent()->FindEntity("Guide"));
        CHECK(game.RunFrame() == "b ");
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("One that can't start is passed over, with an error that says why") {
        Game game;
        const ErrorLog log;
        game.Start().Talk(Ref<Dialogue>()).Talk(CreateRef<Dialogue>()).Talk(Make(Say("Hi")), { .UsesAppTime = true }).Do(game.Note("b"));
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Talk is given a dialogue that is null") != std::string::npos);
        CHECK(log.Errors[1].find("Talk in a sequence is given UsesAppTime") != std::string::npos);

        CHECK(game.RunFrame() == "start Hi ");
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[2].find("has no part Start") != std::string::npos);
    }
}
