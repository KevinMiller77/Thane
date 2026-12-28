#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"
#include "yard.h"

using namespace Thane;

namespace {
    struct Watch : Yard {
        std::function<void()> Note(char letter) {
            return [this, letter] { Heard += letter; };
        }

        void RunFrames(int frames) {
            for (int i = 0; i < frames; i++) {
                Run(1);
                Area->OnUpdateRuntime(Step);
            }
        }

        std::string Heard;
    };

    struct BellRung {};

    class Visitor : public NativeScript {
    public:
        std::function<void()> OnEachUpdate;

    protected:
        void OnUpdate(float ts) override { OnEachUpdate(); }
    };
}

TEST_SUITE("Moves in a sequence") {
    TEST_CASE("A guard walks to a corner, waits there and walks on, each round anew") {
        Watch watch;
        Entity guard = watch.AddMover({ 0.0f, 0.0f, 0.0f });
        watch.Area->StartSequence()
            .MoveTo(guard, { 1.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = watch.Note('a') })
            .Wait(0.25f)
            .MoveAlong(guard, Path({ { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, {} }), { .Speed = 4.0f, .OnDone = watch.Note('b') })
            .Repeat(2);
        watch.RunFrames(2);
        CHECK(IsNear(GetPlace(guard), { 0.5f, 0.0f, 0.0f }));
        watch.RunFrames(2);
        CHECK(watch.Heard == "a");
        CHECK(IsNear(GetPlace(guard), { 1.0f, 0.0f, 0.0f }));

        for (int i = 0; i < 100 && watch.Heard != "aba"; i++)
            watch.RunFrames(1);
        CHECK(watch.Heard == "aba");
        CHECK(Vec3f::Magnitude(GetPlace(guard) - Vec3f(1.0f, 0.0f, 0.0f)) < 0.01f);
        watch.RunFrames(20);
        CHECK(watch.Heard == "abab");
        CHECK(Vec3f::Magnitude(GetPlace(guard)) < 0.01f);
    }

    TEST_CASE("Two at the same time, and the next step comes when both are there") {
        Watch watch;
        Entity first = watch.Add({ 0.0f, 0.0f, 0.0f }), second = watch.Add({ 0.0f, 0.0f, 0.0f });
        const Sequence intro = watch.Area->StartSequence()
            .Together([&](Sequence& both) {
                both.MoveTo(first, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f }).MoveTo(second, { 0.0f, 2.0f, 0.0f }, { .Seconds = 0.5f });
            })
            .Do(watch.Note('a'));
        watch.RunFrames(4);
        CHECK(watch.Heard.empty());
        CHECK(IsNear(GetPlace(first), { 0.5f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(second), { 0.0f, 1.5f, 0.0f }));
        CHECK(intro.GetSecondsLeft() == doctest::Approx(Step));
        watch.RunFrames(1);
        CHECK(watch.Heard == "a");
    }

    TEST_CASE("Finished, everybody is at the end of their way") {
        Watch watch;
        Entity guard = watch.AddMover({ 0.0f, 0.0f, 0.0f }), lift = watch.Add({ 0.0f, 0.0f, 0.0f });
        Sequence intro = watch.Area->StartSequence()
            .MoveTo(guard, { 4.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = watch.Note('a') })
            .MoveAlong(lift, Path({ {}, { 0.0f, 9.0f, 0.0f } }), { .Speed = 1.0f, .OnDone = watch.Note('b') })
            .MoveTo(guard, { 4.0f, 3.0f, 0.0f }, { .Seconds = 1.0f, .OnDone = watch.Note('c') });

        SUBCASE("Before it began") {}
        SUBCASE("On the way") { watch.RunFrames(2); }

        intro.Finish();
        CHECK(watch.Heard == "abc");
        CHECK(IsNear(GetPlace(guard), { 4.0f, 3.0f, 0.0f }));
        CHECK(IsNear(GetPlace(lift), { 0.0f, 9.0f, 0.0f }));
        CHECK(GetVelocity(guard) == Vec2f());
        watch.RunFrames(3);
        CHECK(IsNear(GetPlace(guard), { 4.0f, 3.0f, 0.0f }));
        CHECK(watch.Heard == "abc");
    }

    TEST_CASE("Stopped, who was moved is free at once, for a push back") {
        Watch watch;
        Entity guard = watch.AddMover({ 0.0f, 0.0f, 0.0f });
        Sequence intro = watch.Area->StartSequence();
        SUBCASE("Alone") { intro.MoveTo(guard, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = watch.Note('a') }); }
        SUBCASE("Together") {
            intro.Together([&](Sequence& both) { both.Wait(9.0f).MoveTo(guard, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = watch.Note('a') }); });
        }

        watch.RunFrames(2);
        CHECK(IsNear(GetPlace(guard), { 0.5f, 0.0f, 0.0f }));
        WarningLog warnings;
        intro.Stop();
        guard.GetComponent<MoverComponent2D>().Velocity = { -8.0f, 0.0f };
        watch.RunFrames(1);
        CHECK(IsNear(GetPlace(guard), { -0.5f, 0.0f, 0.0f }));
        CHECK(warnings.Warnings.empty());
        CHECK(watch.Heard.empty());
    }

    TEST_CASE("OnDone can stop or finish the sequence") {
        Watch watch;
        Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        Sequence intro;
        bool finishes = false;
        SUBCASE("Stop") {}
        SUBCASE("Finish") { finishes = true; }

        intro = watch.Area->StartSequence().MoveTo(guard, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = [&] { finishes ? intro.Finish() : intro.Stop(); } }).Do(watch.Note('a'));
        watch.RunFrames(4);
        CHECK(watch.Heard == (finishes ? "a" : ""));
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("Another move of the same entity ends the step, and the sequence goes on") {
        Watch watch;
        Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        watch.Area->StartSequence().MoveTo(guard, { 80.0f, 0.0f, 0.0f }, { .Speed = 4.0f }).Do(watch.Note('a'));
        watch.RunFrames(2);
        watch.Area->MoveTo(guard, { 0.5f, 1.0f, 0.0f }, { .Speed = 4.0f });
        watch.RunFrames(2);
        CHECK(watch.Heard == "a");
        CHECK(IsNear(GetPlace(guard), { 0.5f, 1.0f, 0.0f }));
    }

    TEST_CASE("A step that has ended stays done when its entity goes later, also in a Together") {
        const std::vector<std::function<void(Watch&, Entity, Entity)>> ends = {
            [](Watch& watch, Entity visitor, Entity guide) { watch.Area->MoveTo(visitor, { 0.0f, 9.0f, 0.0f }, { .Speed = 1.0f }); },
            [](Watch& watch, Entity visitor, Entity guide) { watch.Area->AnimateValue(visitor, &TransformComponent::Translation, { 0.0f, 9.0f, 0.0f }, { .Seconds = 9.0f }); },
            [](Watch& watch, Entity visitor, Entity guide) { watch.Area->RemoveEntity(guide); }
        };

        for (size_t i = 0; i < ends.size(); i++) {
            CAPTURE(i);
            Watch watch;
            Entity visitor = watch.Add({ 0.0f, 0.0f, 0.0f }), guide = watch.Add({ 0.0f, 0.0f, 0.0f });
            guide.AddComponent<PathComponent>(Path({ {}, { 80.0f, 0.0f, 0.0f } }));
            watch.Area->StartSequence()
                .Together([&](Sequence& both) { both.MoveAlong(visitor, guide.GetComponent<PathComponent>().GetPath(), { .Speed = 1.0f }).Wait(8.0f * Step); })
                .Do(watch.Note('a'));
            watch.RunFrames(2);
            WarningLog warnings;
            ends[i](watch, visitor, guide);
            watch.RunFrames(2);
            watch.Area->RemoveEntity(visitor);
            watch.RunFrames(2);
            CHECK(watch.Heard.empty());
            watch.RunFrames(4);
            CHECK(watch.Heard == "a");
            CHECK(warnings.Warnings.empty());
        }
    }

    TEST_CASE("A step whose entity is gone is passed over with a warning") {
        Watch watch;
        Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        TimedCalls calls;
        calls.StartSequence().Wait(Step).MoveTo(guard, { 1.0f, 0.0f, 0.0f }, { .Speed = 4.0f }).Do(watch.Note('a'));
        WarningLog warnings;
        SUBCASE("The entity") { watch.Area->RemoveEntity(guard); }
        SUBCASE("The scene") { watch.Area = nullptr; }

        calls.Update(Step, Step);
        CHECK(watch.Heard == "a");
        CHECK(warnings.Warnings.size() == 1);
    }

    TEST_CASE("When the script that gave a function of a move is gone, the sequence ends with a warning, whichever it is") {
        const Path way({ {}, { 8.0f, 0.0f, 0.0f } });
        const std::vector<std::function<void(Sequence&, Entity)>> cases = {
            [](Sequence& intro, Entity guard) { intro.MoveTo(guard, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = [] {} }); },
            [](Sequence& intro, Entity guard) { intro.MoveTo(guard, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnBlocked = [] {} }); },
            [&](Sequence& intro, Entity guard) { intro.MoveAlong(guard, way, { .Speed = 4.0f, .OnPoint = [](int) {} }); }
        };

        for (size_t i = 0; i < cases.size(); i++) {
            CAPTURE(i);
            Watch watch;
            Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f }), visitor = watch.Add({ 0.0f, 0.0f, 0.0f });
            Sequence intro = watch.Area->StartSequence().Wait(2.0f * Step);
            visitor.AddComponent<NativeScriptComponent>().Bind<Visitor>();
            watch.Run(1);
            visitor.GetScript<Visitor>()->OnEachUpdate = [&] {
                cases[i](intro, guard);
                watch.Area->RemoveEntity(visitor);
            };

            WarningLog warnings;
            watch.RunFrames(5);
            CHECK_FALSE(intro.IsRunning());
            CHECK(IsNear(GetPlace(guard), {}));
            REQUIRE(warnings.Warnings.size() == 1);
            CHECK(warnings.Warnings[0].find("ends at step 2 of 2") != std::string::npos);
        }
    }

    TEST_CASE("A script can remove itself in the OnDone of its own move, and the next one comes. Only another round ends with the warning") {
        const std::vector<std::function<void(Sequence&, Entity, const std::function<void()>&)>> cases = {
            [](Sequence& tour, Entity visitor, const std::function<void()>& leave) { tour.MoveTo(visitor, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = leave }); },
            [](Sequence& tour, Entity visitor, const std::function<void()>& leave) { tour.MoveAlong(visitor, Path({ {}, { 0.5f, 0.0f, 0.0f } }), { .Speed = 4.0f, .OnDone = leave }); }
        };

        for (size_t i = 0; i < cases.size(); i++) {
            for (bool isAgain : { false, true }) {
                CAPTURE(i);
                CAPTURE(isAgain);
                Watch watch;
                Entity visitor = watch.Add({ 0.0f, 0.0f, 0.0f }), guard = watch.Add({ 0.0f, 0.0f, 0.0f });
                Sequence tour = watch.Area->StartSequence().Wait(Step);
                visitor.AddComponent<NativeScriptComponent>().Bind<Visitor>();
                watch.Run(1);
                bool hasAdded = false;
                visitor.GetScript<Visitor>()->OnEachUpdate = [&] {
                    if (!std::exchange(hasAdded, true))
                        cases[i](tour, visitor, [&] { watch.Area->RemoveEntity(visitor); });
                };
                watch.Area->OnUpdateRuntime(0.0f);
                tour.MoveTo(guard, { 0.0f, 0.5f, 0.0f }, { .Speed = 4.0f }).Do(watch.Note('a')).Repeat(isAgain ? 2 : 1);

                WarningLog warnings;
                watch.RunFrames(12);
                CHECK_FALSE(visitor.IsValid());
                CHECK(IsNear(GetPlace(guard), { 0.0f, 0.5f, 0.0f }));
                CHECK(watch.Heard == "a");
                CHECK_FALSE(tour.IsRunning());
                CHECK(warnings.Warnings.size() == (isAgain ? 1 : 0));
            }
        }
    }

    TEST_CASE("Who leaves at the last point of its way is done in that same frame, as with OnDone") {
        Watch watch;
        Entity visitor = watch.Add({});
        watch.Area->StartSequence()
            .MoveAlong(visitor, Path({ {}, { 0.5f, 0.0f, 0.0f } }), { .Speed = 4.0f, .OnPoint = [&](int) { watch.Area->RemoveEntity(visitor); } })
            .Do(watch.Note('a'));
        for (int i = 0; i < 10 && visitor.IsValid(); i++)
            watch.RunFrames(1);

        CHECK_FALSE(visitor.IsValid());
        CHECK(watch.Heard == "a");
    }

    TEST_CASE("Who is stopped right before its goal and leaves in OnBlocked was never there, and that is a warning") {
        const Vec3f behindWall(1.1f, 0.0f, 0.0f);
        const std::vector<std::function<void(Sequence&, Entity, const std::function<void()>&)>> cases = {
            [&](Sequence& tour, Entity visitor, const std::function<void()>& leave) { tour.MoveTo(visitor, behindWall, { .Seconds = 0.275f, .OnBlocked = leave, .BlockedAfter = Step }); },
            [&](Sequence& tour, Entity visitor, const std::function<void()>& leave) { tour.MoveAlong(visitor, Path({ {}, behindWall }), { .Speed = 4.0f, .OnBlocked = leave, .BlockedAfter = Step }); }
        };

        for (size_t i = 0; i < cases.size(); i++) {
            for (int rounds : { 1, 2 }) {
                CAPTURE(i);
                CAPTURE(rounds);
                Watch watch;
                Entity visitor = watch.AddMover({});
                watch.AddWall({ 2.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
                Vec3f last;
                Sequence tour = watch.Area->StartSequence();
                cases[i](tour, visitor, [&] {
                    last = GetPlace(visitor);
                    watch.Area->RemoveEntity(visitor);
                });
                tour.Do([&] {
                    watch.Heard += 'a';
                    CHECK_FALSE(visitor.IsValid());
                }).Repeat(rounds);

                WarningLog warnings;
                watch.RunFrames(10);
                CHECK(last.X == doctest::Approx(1.0f).epsilon(0.02));
                CHECK(watch.Heard == std::string(rounds, 'a'));
                REQUIRE(warnings.Warnings.size() == 1);
                CHECK(warnings.Warnings[0].find("goes on without this step") != std::string::npos);
            }
        }
    }

    TEST_CASE("One that arrived in an earlier frame of a Together takes no time from what follows") {
        Watch watch;
        Entity guard = watch.Add({});
        watch.Area->StartSequence()
            .Together([&](Sequence& both) { both.MoveTo(guard, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f }).Wait(3.0f * Step); })
            .Wait(Step)
            .Do(watch.Note('a'));
        watch.RunFrames(2);
        CHECK(IsNear(GetPlace(guard), { 0.5f, 0.0f, 0.0f }));

        watch.Area->OnUpdateRuntime(2.0f * Step);
        CHECK(watch.Heard == "a");
    }

    TEST_CASE("A script that removes itself in OnPoint or OnBlocked of its own move doesn't end the sequence. If it wasn't there yet, that is a warning") {
        struct Leaving {
            std::function<void(Watch&, Sequence&, Entity, const std::function<void()>&)> AddMove;
            size_t WarningCount;
        };
        const Vec3f middle(0.5f, 0.0f, 0.0f), distant(8.0f, 0.0f, 0.0f);
        const std::vector<Leaving> cases = {
            { [&](Watch& watch, Sequence& tour, Entity visitor, const std::function<void()>& leave) {
                tour.MoveAlong(visitor, Path({ {}, middle }), { .Speed = 4.0f, .OnPoint = [leave](int) { leave(); } });
            }, 0 },
            { [&](Watch& watch, Sequence& tour, Entity visitor, const std::function<void()>& leave) {
                tour.MoveAlong(visitor, Path({ {}, middle, distant }), { .Speed = 4.0f, .OnPoint = [leave](int) { leave(); } });
            }, 1 },
            { [&](Watch& watch, Sequence& tour, Entity visitor, const std::function<void()>& leave) {
                watch.AddWall({ 2.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
                tour.MoveTo(visitor, distant, { .Speed = 4.0f, .OnBlocked = leave, .BlockedAfter = Step });
            }, 1 },
            { [&](Watch& watch, Sequence& tour, Entity visitor, const std::function<void()>& leave) {
                Entity ship = watch.Add({}, "Ship");
                ship.AddComponent<PathComponent>(Path({ {}, distant }));
                watch.Area->After(4.0f * Step, [&watch, ship] { watch.Area->RemoveEntity(ship); });
                tour.MoveAlong(visitor, ship.GetComponent<PathComponent>().GetPath(), { .Speed = 4.0f, .OnBlocked = leave });
            }, 1 }
        };

        for (size_t i = 0; i < cases.size(); i++) {
            for (int steps : { 1, 2 }) {
                for (bool isTogether : { false, true }) {
                    CAPTURE(i);
                    CAPTURE(steps);
                    CAPTURE(isTogether);
                    Watch watch;
                    Entity visitor = watch.AddMover({}), guard = watch.Add({});
                    Sequence tour = watch.Area->StartSequence().Wait(Step);
                    visitor.AddComponent<NativeScriptComponent>().Bind<Visitor>();
                    watch.Run(1);
                    bool hasAdded = false;
                    visitor.GetScript<Visitor>()->OnEachUpdate = [&] {
                        if (std::exchange(hasAdded, true))
                            return;

                        const std::function<void()> leave = [&] { watch.Area->RemoveEntity(visitor); };
                        if (isTogether)
                            tour.Together([&](Sequence& all) { cases[i].AddMove(watch, all, visitor, leave); });
                        else
                            cases[i].AddMove(watch, tour, visitor, leave);
                    };
                    watch.Area->OnUpdateRuntime(0.0f);
                    tour.MoveTo(guard, { 0.0f, 0.5f, 0.0f }, { .Speed = 4.0f }).Do(watch.Note('a'));

                    WarningLog warnings;
                    for (int frame = 0; frame < 20; frame++) {
                        watch.Run(steps);
                        watch.Area->OnUpdateRuntime(Step * (float)steps);
                    }
                    CHECK_FALSE(visitor.IsValid());
                    CHECK(watch.Heard == "a");
                    REQUIRE(warnings.Warnings.size() == cases[i].WarningCount);
                    if (cases[i].WarningCount > 0)
                        CHECK(warnings.Warnings[0].find("goes on without this step") != std::string::npos);
                }
            }
        }
    }

    TEST_CASE("When the script goes while the entity that it moves is on its way, the sequence ends with a warning") {
        Watch watch;
        Entity guard = watch.Add({}), visitor = watch.Add({});
        Sequence tour = watch.Area->StartSequence().Wait(Step);
        visitor.AddComponent<NativeScriptComponent>().Bind<Visitor>();
        watch.Run(1);
        bool hasAdded = false;
        visitor.GetScript<Visitor>()->OnEachUpdate = [&] {
            if (!std::exchange(hasAdded, true))
                tour.MoveTo(guard, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = [] {} });
        };
        watch.Area->OnUpdateRuntime(0.0f);
        watch.RunFrames(4);
        CHECK(GetPlace(guard).X > 0.0f);
        CHECK(tour.IsRunning());

        WarningLog warnings;
        watch.Area->RemoveEntity(visitor);
        watch.RunFrames(1);
        CHECK_FALSE(tour.IsRunning());
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("ends at step 2 of 2") != std::string::npos);
    }

    TEST_CASE("The frame in which it arrives belongs to the move, also in a Together, but one that ends without it doesn't") {
        for (bool isTogether : { false, true }) {
            CAPTURE(isTogether);
            Watch watch;
            Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f });
            Sequence intro = watch.Area->StartSequence();
            if (isTogether)
                intro.Together([&](Sequence& all) { all.MoveTo(guard, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f }); });
            else
                intro.MoveTo(guard, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f });
            intro.Wait(Step).Do(watch.Note('a'));

            watch.RunFrames(2);
            CHECK(IsNear(GetPlace(guard), { 0.5f, 0.0f, 0.0f }));
            CHECK(watch.Heard.empty());
            watch.RunFrames(1);
            CHECK(watch.Heard == "a");
        }

        Watch watch;
        Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        watch.Area->StartSequence()
            .Together([&](Sequence& all) { all.MoveTo(guard, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f }).UntilEvent<BellRung>(); })
            .Wait(Step)
            .Do(watch.Note('b'));
        watch.RunFrames(2);
        Events::Send(BellRung());
        watch.RunFrames(1);
        CHECK(watch.Heard == "b");
    }

    TEST_CASE("A move that the OnDone of another one adds to a Together comes once in each round") {
        Watch watch;
        Entity lift = watch.Add({ 0.0f, 0.0f, 0.0f }), guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        watch.Area->StartSequence()
            .Together([&](Sequence& all) {
                all.MoveTo(lift, { 0.5f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = [&, all]() mutable {
                    all.MoveTo(guard, { 0.0f, 0.5f, 0.0f }, { .Speed = 4.0f, .OnDone = watch.Note('+') });
                } });
            })
            .Do(watch.Note('c'))
            .Repeat(3);
        watch.RunFrames(30);
        CHECK(watch.Heard == "+c+c+c");
    }

    TEST_CASE("What can't be is an error where it is written, and the sequence goes on") {
        Watch watch;
        Entity guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        ErrorLog errors;
        watch.Area->StartSequence().MoveTo(guard, { 1.0f, 0.0f, 0.0f }, {}).MoveAlong(guard, Path(), { .Speed = 1.0f }).Do(watch.Note('a'));
        CHECK(errors.Errors.size() == 2);
        watch.RunFrames(1);
        CHECK(watch.Heard == "a");
    }

    TEST_CASE("Only what a ship does from its turn on carries who walks on it") {
        Watch watch;
        Entity ship = watch.Add({ 0.0f, 0.0f, 0.0f }), guard = watch.Add({ 0.0f, 0.0f, 0.0f });
        ship.AddComponent<PathComponent>(Path({ {}, { 0.0f, 8.0f, 0.0f } }));
        watch.Area->StartSequence().Wait(Step).MoveAlong(guard, ship.GetComponent<PathComponent>().GetPath(), { .Speed = 4.0f });
        ship.GetComponent<TransformComponent>().Translation.X = 1.0f;
        watch.RunFrames(1);
        watch.RunFrames(1);
        CHECK(IsNear(GetPlace(guard), { 0.5f, 0.0f, 0.0f }));

        ship.GetComponent<TransformComponent>().Translation.X = 3.0f;
        watch.RunFrames(2);
        CHECK(IsNear(GetPlace(guard), { 3.0f, 0.5f, 0.0f }));
    }
}
