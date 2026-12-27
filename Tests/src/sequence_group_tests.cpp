#include <doctest/doctest.h>

#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    struct LapDone {};

    struct Race {
        std::function<void()> Note(char letter) {
            return [this, letter] { Heard += letter; };
        }

        std::function<void(float)> Follow(size_t car) {
            return [this, car](float part) { Cars[car] = part; };
        }

        std::string RunFrame(float seconds) {
            Heard.clear();
            Calls.Update(seconds, seconds);

            return Heard;
        }

        std::string Heard;
        std::vector<float> Cars = { 0.0f, 0.0f };
        TimedCalls Calls;
    };
}

TEST_SUITE("Together and Repeat") {
    TEST_CASE("What is together runs at the same time, and the next step comes when all of it is done") {
        Race race;
        const Sequence start = race.Calls.StartSequence()
            .Together([&](Sequence& all) {
                all.Animate(race.Follow(0), { .Seconds = 1.0f, .OnDone = race.Note('a') });
                all.Animate(race.Follow(1), { .Seconds = 2.0f, .OnDone = race.Note('b') });
                all.Do(race.Note('0'));
            })
            .Do(race.Note('c'));
        CHECK(start.GetSecondsLeft() == 2.0f);
        CHECK(race.RunFrame(0.5f) == "0");
        CHECK(race.Cars == std::vector<float> { 0.5f, 0.25f });
        CHECK(start.GetStep() == 1);
        CHECK(race.RunFrame(1.0f) == "a");
        CHECK(race.Cars == std::vector<float> { 1.0f, 0.75f });
        CHECK(race.RunFrame(0.5f) == "bc");
        CHECK_FALSE(start.IsRunning());
    }

    TEST_CASE("In a long frame its ends come in order, also with timers, and what follows counts from the last") {
        Race race;
        race.Calls.StartSequence()
            .Together([&](Sequence& all) {
                all.Animate(race.Follow(0), { .Seconds = 1.0f, .OnDone = race.Note('c') });
                all.Animate(race.Follow(1), { .Seconds = 0.5f, .OnDone = race.Note('a') });
            })
            .Wait(0.5f)
            .Do(race.Note('e'));
        race.Calls.After(0.75f, race.Note('b'));
        race.Calls.After(1.25f, race.Note('d'));
        CHECK(race.RunFrame(2.0f) == "abcde");
    }

    TEST_CASE("An Until in it is asked once a frame, however many of the others end in it") {
        Race race;
        int asked = 0;
        race.Calls.StartSequence()
            .Together([&](Sequence& all) {
                all.Until([&] { return ++asked == 3; });
                all.Wait(0.25f);
                all.Wait(0.5f);
            })
            .Do(race.Note('a'));
        race.RunFrame(1.0f);
        CHECK(asked == 1);
        CHECK(race.RunFrame(1.0f).empty());
        CHECK(race.RunFrame(1.0f) == "a");
    }

    TEST_CASE("Finished, each of it is at its end once, in the order it was added") {
        Race race;
        Sequence start = race.Calls.StartSequence()
            .Together([&](Sequence& all) {
                all.Do(race.Note('a'));
                all.Animate(race.Follow(0), { .Seconds = 1.0f, .OnDone = race.Note('b') });
                all.Together([&](Sequence& inner) { inner.Wait(5.0f).Do(race.Note('c')); });
            })
            .Do(race.Note('d'));

        SUBCASE("Before it began") {
            start.Finish();
            CHECK(race.Heard == "abcd");
        }

        SUBCASE("In the middle") {
            CHECK(race.RunFrame(0.5f) == "ac");
            race.Heard.clear();
            start.Finish();
            CHECK(race.Heard == "bd");
        }

        CHECK(race.Cars[0] == 1.0f);
    }

    TEST_CASE("One of it can stop, finish or add to the sequence, and nothing comes twice") {
        Race race;
        Sequence start;
        std::function<void(Sequence&)> act;
        std::string expected;
        SUBCASE("Stop") {
            act = [&](Sequence&) { start.Stop(); };
            expected = "a";
        }
        SUBCASE("Finish") {
            act = [&](Sequence&) { start.Finish(); };
            expected = "abc";
        }
        SUBCASE("Add") {
            act = [&](Sequence& all) { all.Do(race.Note('+')); };
            expected = "ab+c";
        }

        start = race.Calls.StartSequence()
            .Together([&](Sequence& all) { all.Do([&, all]() mutable { race.Heard += 'a'; act(all); }).Do(race.Note('b')); })
            .Do(race.Note('c'));
        CHECK(race.RunFrame(1.0f) == expected);
        CHECK_FALSE(start.IsRunning());
    }

    TEST_CASE("Once it is over, what its functions have captured is gone, also when one has captured the group itself") {
        Race race;
        Ref<int> treasure = CreateRef<int>(1);
        const std::weak_ptr<int> captured = treasure;
        Sequence start = race.Calls.StartSequence().Together([&](Sequence& all) { all.Wait(1.0f).Do([all, treasure] {}); });
        treasure = nullptr;
        CHECK_FALSE(captured.expired());

        SUBCASE("Done") { race.RunFrame(1.0f); }
        SUBCASE("Finished") { start.Finish(); }
        SUBCASE("All are stopped") { race.Calls.StopAll(); }

        CHECK(captured.expired());
    }

    TEST_CASE("What an OnDone adds begins right then, and the next step waits for it too") {
        struct Case { std::function<void(Race&, Sequence&)> Add; std::string Expected; };
        const std::vector<Case> cases = {
            { [](Race& race, Sequence& all) { all.Do(race.Note('+')); }, "a+c" },
            { [](Race& race, Sequence& all) { all.Wait(0.25f); }, "ac" },
            { [](Race& race, Sequence& all) { all.Animate(race.Follow(1), { .Seconds = 0.25f, .OnDone = race.Note('+') }); }, "a+c" }
        };

        for (const Case& one : cases) {
            for (int frames : { 1, 8 }) {
                CAPTURE(frames);
                Race race;
                race.Calls.StartSequence()
                    .Together([&](Sequence& all) {
                        all.Animate(race.Follow(0), { .Seconds = 0.5f, .OnDone = [&, all]() mutable { race.Heard += 'a'; one.Add(race, all); } });
                    })
                    .Do(race.Note('c'));

                std::string heard;
                for (int i = 0; i < frames; i++)
                    heard += race.RunFrame(1.0f / (float)frames);
                CHECK(heard == one.Expected);
            }
        }
    }

    TEST_CASE("What is added to it from outside comes too, but once it is over that is an error") {
        Race race;
        Sequence kept;
        Sequence start = race.Calls.StartSequence().Together([&](Sequence& all) { kept = all.Wait(1.0f); }).Wait(1.0f).Do(race.Note('c'));
        kept.Do(race.Note('a'));
        CHECK(race.RunFrame(0.5f) == "a");
        kept.Wait(0.25f).Do(race.Note('b'));
        CHECK(race.RunFrame(0.25f) == "b");

        ErrorLog errors;
        CHECK(race.RunFrame(0.5f).empty());
        kept.Do(race.Note('x'));
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Do is added to a Together that is over") != std::string::npos);
        CHECK(race.RunFrame(0.75f) == "c");
    }

    TEST_CASE("A step that always adds itself again without any time in between is an error, and stops the sequence") {
        for (bool isTogether : { false, true }) {
            for (bool isFinished : { false, true }) {
                CAPTURE(isTogether);
                CAPTURE(isFinished);

                Race race;
                ErrorLog errors;
                int count = 0;
                Sequence start = race.Calls.StartSequence(), steps = start;
                const std::function<void()> again = [&] {
                    count++;
                    steps.Do(again);
                };

                if (isTogether)
                    start.Together([&](Sequence& all) { steps = all.Do(again); });
                else
                    start.Do(again);

                if (isFinished)
                    start.Finish();
                else
                    race.RunFrame(1.0f);

                CHECK(count == Events::MaxDepth);
                CHECK_FALSE(start.IsRunning());
                REQUIRE(errors.Errors.size() == 1);
                CHECK(errors.Errors[0].find("this probably never ends") != std::string::npos);
            }
        }
    }

    TEST_CASE("In a Together, an Animate of 0 seconds whose OnDone adds the same again is that error too") {
        for (bool isInAnother : { false, true }) {
            CAPTURE(isInAnother);
            Race race;
            ErrorLog errors;
            Sequence group;
            int count = 0;
            const std::function<void()> again = [&] {
                if (++count < Events::MaxDepth * 10)
                    group.Animate([](float) {}, { .Seconds = 0.0f, .OnDone = again });
            };
            const auto addAgain = [&](Sequence& all) {
                group = all;
                again();
            };

            Sequence start = race.Calls.StartSequence();
            if (isInAnother)
                start.Together([&](Sequence& all) { all.Together(addAgain); });
            else
                start.Together(addAgain);
            race.RunFrame(1.0f);
            CHECK(count == Events::MaxDepth + 1);
            CHECK_FALSE(start.IsRunning());
            REQUIRE(errors.Errors.size() == 1);
            CHECK(errors.Errors[0].find("this probably never ends") != std::string::npos);
        }
    }

    TEST_CASE("Steps that are added to a Together in many frames or with time in between are no error") {
        Race race;
        ErrorLog errors;
        Sequence group;
        const Sequence start = race.Calls.StartSequence().Together([&](Sequence& all) { group = all.Wait(100.0f); });
        const int enough = Events::MaxDepth * 2;
        for (int i = 0; i < enough; i++) {
            group.Do(race.Note('a'));
            CHECK(race.RunFrame(0.0f) == "a");
        }

        int count = 0;
        const std::function<void()> again = [&] {
            if (++count < enough)
                group.Animate([](float) {}, { .Seconds = 0.5f, .OnDone = again });
        };
        again();
        race.RunFrame(50.0f);
        CHECK(count == enough);
        CHECK(start.IsRunning());
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("With a Wait in between, one that adds itself goes on as long as it likes, and only when it is finished that is an error") {
        Race race;
        ErrorLog errors;
        Sequence patrol = race.Calls.StartSequence();
        int count = 0;
        const std::function<void()> again = [&] {
            count++;
            patrol.Wait(1.0f).Do(again);
        };
        patrol.Do(again);

        race.RunFrame(99.5f);
        CHECK(count == 100);
        CHECK(errors.Errors.empty());

        patrol.Finish();
        CHECK(count == 101 + Events::MaxDepth);
        CHECK_FALSE(patrol.IsRunning());
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("An empty one is done at once, and one that never ends can be finished") {
        Race race;
        race.Calls.StartSequence().Together([](Sequence&) {}).Do(race.Note('a'));
        CHECK(race.RunFrame(0.0f) == "a");

        Sequence start = race.Calls.StartSequence().Together([&](Sequence& all) { all.Animate(race.Follow(0), { .Seconds = 1.0f, .Times = Forever }).Wait(0.25f); }).Do(race.Note('b'));
        CHECK(race.RunFrame(100.5f).empty());
        start.Finish();
        CHECK(race.Heard == "b");
        CHECK(race.Cars[0] == 0.5f);
    }

    TEST_CASE("A speed in it lasts as long as the sequence, and ends at once when that is stopped") {
        Ref<Scene> track = CreateRef<Scene>(RenderPassSpecification());
        Sequence start = track->StartSequence().Together([](Sequence& all) { all.ChangeSpeed(0.5f).Wait(1.0f); }).Wait(1.0f);
        track->OnUpdateRuntime(0.5f);
        track->OnUpdateRuntime(0.5f);
        CHECK(track->GetSpeed() == 0.5f);
        start.Stop();
        CHECK(track->GetSpeed() == 1.0f);
    }

    TEST_CASE("Repeat plays all from the first step so many times, and then goes on") {
        Race race;
        const Sequence blink = race.Calls.StartSequence().Do(race.Note('a')).Animate(race.Follow(0), { .Seconds = 1.0f }).Repeat(3).Do(race.Note('b'));
        CHECK(race.RunFrame(0.5f) == "a");
        CHECK(race.RunFrame(1.0f) == "a");
        CHECK(race.Cars[0] == 0.5f);
        CHECK(race.RunFrame(1.5f) == "ab");
        CHECK_FALSE(blink.IsRunning());
    }

    TEST_CASE("Forever it goes on, and finished it ends after the round it is in") {
        Race race;
        Sequence patrol = race.Calls.StartSequence().Wait(1.0f).Do(race.Note('a')).Wait(1.0f).Do(race.Note('b')).Repeat(Forever);
        CHECK(race.RunFrame(4.5f) == "abab");
        CHECK(race.RunFrame(1.0f) == "a");
        race.Heard.clear();
        patrol.Finish();
        CHECK(race.Heard == "b");
        CHECK_FALSE(patrol.IsRunning());
    }

    TEST_CASE("In a second round, what is together begins anew, and finished it is all done again") {
        Race race;
        Sequence laps = race.Calls.StartSequence()
            .Wait(1.0f)
            .Together([&](Sequence& all) { all.Do(race.Note('a')).Animate(race.Follow(0), { .Seconds = 1.0f, .OnDone = race.Note('b') }); })
            .Repeat(2);
        CHECK(race.RunFrame(2.5f) == "ab");
        race.Heard.clear();
        laps.Finish();
        CHECK(race.Heard == "ab");
    }

    TEST_CASE("A round that takes no time, or almost none, comes once a frame, so the game doesn't hang") {
        Race race;

        SUBCASE("None") { race.Calls.StartSequence().Do(race.Note('a')).Until([] { return true; }).Repeat(Forever); }
        SUBCASE("Almost none") { race.Calls.StartSequence().Do(race.Note('a')).Wait(1e-20f).Repeat(Forever); }
        SUBCASE("So little that a second would have a hundred million of them") { race.Calls.StartSequence().Do(race.Note('a')).Wait(1e-8f).Repeat(Forever); }

        for (int i = 0; i < 4; i++)
            CHECK(race.RunFrame(1.0f) == "a");

        CHECK(race.RunFrame(0.0f) == "a");
    }

    TEST_CASE("Repeat of 0 times or in a Together, and a Together without a function, are errors and left out") {
        Race race;
        ErrorLog errors;
        SUBCASE("0 times") { race.Calls.StartSequence().Do(race.Note('a')).Repeat(0); }
        SUBCASE("In a Together") { race.Calls.StartSequence().Together([&](Sequence& all) { all.Do(race.Note('a')).Repeat(2); }); }
        SUBCASE("No function") { race.Calls.StartSequence().Together(nullptr).Do(race.Note('a')); }

        CHECK(errors.Errors.size() == 1);
        CHECK(race.RunFrame(1.0f) == "a");
        CHECK(race.RunFrame(1.0f).empty());
    }

    TEST_CASE("Two Repeat in one, and the first counts anew in each round of the second") {
        Race race;
        race.Calls.StartSequence().Wait(0.25f).Do(race.Note('a')).Repeat(2).Do(race.Note('b')).Repeat(2).Do(race.Note('c'));
        CHECK(race.RunFrame(1.0f) == "aabaabc");
    }

    TEST_CASE("In its last round, the time that is left counts the steps that still come") {
        Race race;
        const Sequence laps = race.Calls.StartSequence()
            .Wait(1.0f)
            .Animate(race.Follow(0), { .Seconds = 1.0f })
            .Together([&](Sequence& all) { all.Animate(race.Follow(1), { .Seconds = 2.0f }); })
            .Repeat(2);
        CHECK(std::isinf(laps.GetSecondsLeft()));
        race.RunFrame(4.5f);
        CHECK(laps.GetSecondsLeft() == 3.5f);
    }

    TEST_CASE("UntilEvent waits for a new event in each round") {
        Race race;
        race.Calls.StartSequence().UntilEvent<LapDone>().Do(race.Note('a')).Repeat(3);
        race.RunFrame(0.25f);
        for (int i = 0; i < 2; i++) {
            Events::Send(LapDone());
            CHECK(race.RunFrame(0.25f) == "a");
            CHECK(race.RunFrame(0.25f).empty());
        }
    }

    TEST_CASE("In each round, UntilEvent doesn't count an event that came before its turn") {
        Race race;
        race.Calls.StartSequence().Wait(1.0f).UntilEvent<LapDone>().Do(race.Note('a')).Repeat(Forever);
        CHECK(race.RunFrame(1.0f).empty());
        for (int i = 0; i < 3; i++) {
            Events::Send(LapDone());
            CHECK(race.RunFrame(0.5f) == "a");
            Events::Send(LapDone());
            CHECK(race.RunFrame(1.0f).empty());
            CHECK(race.RunFrame(1.0f).empty());
        }
    }

    TEST_CASE("What a function adds to a Together is for that round, so it comes once in each") {
        Race race;
        Ref<int> flag = CreateRef<int>(0);
        const std::weak_ptr<int> captured = flag;
        race.Calls.StartSequence()
            .Together([&](Sequence& all) {
                all.Animate(race.Follow(0), { .Seconds = 0.5f, .OnDone = [&, all]() mutable {
                    all.Do([&race, flag] { race.Heard += '+'; }).Together([&](Sequence& inner) { inner.Wait(0.5f).Do(race.Note('i')); });
                    flag = nullptr;
                } });
            })
            .Do(race.Note('c'))
            .Repeat(3);
        CHECK(race.RunFrame(0.75f) == "+i");
        CHECK_FALSE(captured.expired());
        CHECK(race.RunFrame(0.5f) == "c");
        CHECK(captured.expired());
        CHECK(race.RunFrame(1.75f) == "+ic+ic");
        CHECK(race.RunFrame(5.0f).empty());
    }

    TEST_CASE("A speed in it doesn't add up from round to round") {
        Ref<Scene> track = CreateRef<Scene>(RenderPassSpecification());
        Sequence start = track->StartSequence().ChangeSpeed(0.5f).Wait(0.25f).Repeat(Forever);
        for (int i = 0; i < 8; i++) {
            track->OnUpdateRuntime(0.25f);
            CHECK(track->GetSpeed() == 0.5f);
        }
    }
}
