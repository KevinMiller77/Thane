#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <utility>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town );

    struct LampLit {};

    struct Lamp {
        float Light = 0.0f;
        int Moths = 0;
    };

    struct Night {
        Night() { Street.AddComponent<Lamp>(); }

        std::function<void()> Note(char letter) {
            return [this, letter] { Heard += letter; };
        }

        Lamp& GetLamp() { return Street.GetComponent<Lamp>(); }
        void RunFrame(float seconds) { Calls.Update(seconds, seconds); }

        std::string Heard;
        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());
        Entity Street = World->CreateEntity("Street");
        TimedCalls Calls;
    };

    class Guide : public NativeScript {
    public:
        Sequence Start() { return StartSequence(); }
    };

    class Clockwork : public NativeScript {
    public:
        std::function<void()> InNextStep;

    protected:
        void OnFixedUpdate(float dt) override {
            if (const std::function<void()> run = std::exchange(InNextStep, nullptr))
                run();
        }
    };

    class Menu : public AppState {
    public:
        Sequence Start() { return StartSequence(); }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            RunFrame(0.0f);
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void RunFrame(float ts) { RunAppFrame(ts, 0.25f, 20, [](float dt) {}); }
    };
}

TEST_SUITE("Animations in a sequence") {
    TEST_CASE("The next step comes when an animation is done, in a long frame too, and the next one goes on from there") {
        Night night;
        night.Calls.StartSequence()
            .AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 1.0f, .OnDone = night.Note('a') })
            .Do(night.Note('b'))
            .AnimateValue(night.Street, &Lamp::Light, 3.0f, { .Seconds = 1.0f, .Delay = 0.5f })
            .Do(night.Note('c'));
        night.RunFrame(0.5f);
        CHECK(night.GetLamp().Light == 0.5f);
        CHECK(night.Heard.empty());

        night.RunFrame(1.5f);
        CHECK(night.Heard == "ab");
        CHECK(night.GetLamp().Light == 2.0f);
        night.RunFrame(0.5f);
        CHECK(night.Heard == "abc");
        CHECK(night.GetLamp().Light == 3.0f);
    }

    TEST_CASE("Animate is a step too, and one of 0 seconds takes no time") {
        Night night;
        float part = 0.0f;
        night.Calls.StartSequence().Animate([&](float now) { part = now; }, { .Seconds = 0.0f }).Do(night.Note('a')).Animate([&](float now) { part = now; }, { .Seconds = 1.0f });
        night.RunFrame(0.25f);
        CHECK(night.Heard == "a");
        CHECK(part == 0.25f);
    }

    TEST_CASE("Finished, every value is at its end, and an animation that goes on forever ends where it is") {
        Night night;
        Sequence intro = night.Calls.StartSequence()
            .AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 1.0f, .OnDone = night.Note('a') })
            .Do(night.Note('b'))
            .AnimateValue(night.Street, &Lamp::Light, 5.0f, { .Seconds = 1.0f, .Times = Forever })
            .AnimateValue(night.Street, &Lamp::Moths, 7, { .Seconds = 1.0f, .OnDone = night.Note('c') });

        SUBCASE("At its start") { night.RunFrame(0.25f); }
        SUBCASE("Before it began") {}

        intro.Finish();
        CHECK(night.Heard == "abc");
        CHECK(night.GetLamp().Light == 1.0f);
        CHECK(night.GetLamp().Moths == 7);
    }

    TEST_CASE("Stopped, the values stay where they are, and the field is free") {
        Night night;
        Sequence intro = night.Calls.StartSequence().AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 1.0f, .OnDone = night.Note('a') });
        night.RunFrame(0.5f);
        intro.Stop();
        night.RunFrame(1.0f);
        CHECK(night.GetLamp().Light == 0.5f);
        CHECK(night.Heard.empty());
    }

    TEST_CASE("Another animation of the field ends the step, and the sequence goes on") {
        Night night;
        night.Calls.StartSequence().AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 10.0f }).Do(night.Note('a'));
        night.RunFrame(1.0f);
        night.Calls.AnimateValue(night.Street, &Lamp::Light, 0.0f, { .Seconds = 0.5f });
        night.RunFrame(0.5f);
        CHECK(night.Heard == "a");
        CHECK(night.GetLamp().Light == 0.0f);
    }

    TEST_CASE("A step whose entity is gone is passed over with a warning") {
        Night night;
        Sequence intro = night.Calls.StartSequence().Wait(1.0f).AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 1.0f }).Do(night.Note('a'));
        WarningLog warnings;
        SUBCASE("The entity") { night.World->RemoveEntity(night.Street); }
        SUBCASE("The component") { night.Street.RemoveComponent<Lamp>(); }
        SUBCASE("The scene") { night.World = nullptr; }

        night.RunFrame(1.0f);
        CHECK(night.Heard == "a");
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("the Lamp of Street") != std::string::npos);
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("One that ends in the middle, because its entity goes or another animation takes over, leaves its time to the next step") {
        Night night;
        Entity other = night.World->CreateEntity("Other");
        other.AddComponent<Lamp>();
        bool isFinished = false;
        size_t warned = 1;
        Sequence intro = night.Calls.StartSequence().AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 10.0f }).AnimateValue(other, &Lamp::Light, 4.0f, { .Seconds = 1.0f });
        night.RunFrame(0.5f);

        WarningLog warnings;
        SUBCASE("The entity") { night.World->RemoveEntity(night.Street); }
        SUBCASE("The component, and the sequence is finished") {
            night.Street.RemoveComponent<Lamp>();
            isFinished = true;
        }
        SUBCASE("Another animation") {
            night.Calls.AnimateValue(night.Street, &Lamp::Light, 0.0f, { .Seconds = 5.0f });
            warned = 0;
        }

        if (isFinished)
            intro.Finish();
        else
            night.RunFrame(0.5f);
        CHECK(other.GetComponent<Lamp>().Light == (isFinished ? 4.0f : 2.0f));
        CHECK(warnings.Warnings.size() == warned);
    }

    TEST_CASE("What ends between two frames leaves the whole next one to what follows, also in a Together") {
        Night night;
        const std::function<void(Sequence&)> addAnimation = [&](Sequence& steps) { steps.AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 10.0f }); };
        const std::function<void(Sequence&)> addEvent = [](Sequence& steps) { steps.UntilEvent<LampLit>(); };
        for (const auto& add : { addAnimation, addEvent }) {
            for (bool isTogether : { false, true }) {
                CAPTURE(isTogether);
                night.Heard.clear();
                Sequence intro = night.Calls.StartSequence();
                if (isTogether)
                    intro.Together([&](Sequence& all) { add(all); all.Wait(0.25f); });
                else
                    add(intro);
                intro.Wait(0.5f).Do(night.Note('a'));
                night.RunFrame(0.5f);

                night.Calls.AnimateValue(night.Street, &Lamp::Light, 0.0f, { .Seconds = 0.0f });
                Events::Send(LampLit());
                night.RunFrame(0.5f);
                CHECK(night.Heard == "a");
            }
        }
    }

    TEST_CASE("What a timer ends during a frame leaves nothing of it to what follows, also in a Together and in another round") {
        const std::function<void(Sequence&, Entity)> addAnimation = [](Sequence& steps, Entity street) { steps.AnimateValue(street, &Lamp::Light, 1.0f, { .Seconds = 10.0f }); };
        const std::function<void(Sequence&, Entity)> addEvent = [](Sequence& steps, Entity street) { steps.UntilEvent<LampLit>(); };
        for (const auto& add : { addAnimation, addEvent }) {
            for (bool isTogether : { false, true }) {
                CAPTURE(isTogether);
                Night night;
                Sequence intro = night.Calls.StartSequence();
                if (isTogether)
                    intro.Together([&](Sequence& all) { add(all, night.Street); all.Wait(0.25f); });
                else
                    add(intro, night.Street);
                intro.Wait(0.5f).Do(night.Note('a')).Repeat(3);

                const auto end = [&] {
                    night.Calls.AnimateValue(night.Street, &Lamp::Light, 0.0f, { .Seconds = 0.0f });
                    Events::Send(LampLit());
                };
                night.Calls.After(0.875f, end);
                night.RunFrame(1.0f);
                CHECK(night.Heard.empty());
                night.RunFrame(0.25f);
                CHECK(night.Heard.empty());
                night.RunFrame(0.25f);
                CHECK(night.Heard == "a");

                end();
                night.Calls.After(0.875f, end);
                night.RunFrame(1.0f);
                CHECK(night.Heard == "aa");
                night.RunFrame(0.25f);
                CHECK(night.Heard == "aa");
                night.RunFrame(0.25f);
                CHECK(night.Heard == "aaa");
            }
        }
    }

    TEST_CASE("When a timer removes the entity during a frame, nothing of it is left to what follows either") {
        for (bool isTogether : { false, true }) {
            CAPTURE(isTogether);
            Night night;
            const auto addAnimation = [&](Sequence& steps) { steps.AnimateValue(night.Street, &Lamp::Light, 1.0f, { .Seconds = 10.0f }); };
            Sequence intro = night.Calls.StartSequence();
            if (isTogether)
                intro.Together([&](Sequence& all) { addAnimation(all); all.Wait(0.25f); });
            else
                addAnimation(intro);
            intro.Wait(0.5f).Do(night.Note('a'));

            WarningLog warnings;
            night.Calls.After(0.875f, [&] { night.World->RemoveEntity(night.Street); });
            night.RunFrame(1.0f);
            night.RunFrame(0.25f);
            CHECK(night.Heard.empty());
            night.RunFrame(0.25f);
            CHECK(night.Heard == "a");
            CHECK(warnings.Warnings.size() == 1);
        }
    }

    TEST_CASE("What a physics step ends leaves nothing of that frame to what follows, but what ended before the frame leaves all of it") {
        enum class End { Event, OtherAnimation, EntityGone };
        for (End end : { End::Event, End::OtherAnimation, End::EntityGone }) {
            for (bool isInStep : { true, false }) {
                for (bool isOfState : { false, true }) {
                    for (auto [beside, isNested] : { std::pair(0.0f, false), std::pair(0.25f, false), std::pair(0.5f, false), std::pair(0.25f, true), std::pair(0.5f, true) }) {
                        CAPTURE(end);
                        CAPTURE(isInStep);
                        CAPTURE(isOfState);
                        CAPTURE(beside);
                        CAPTURE(isNested);
                        Game game;
                        Scene& town = *Scenes::GetCurrent();
                        Entity street = town.CreateEntity("Street"), tower = town.CreateEntity("Tower");
                        street.AddComponent<Lamp>();
                        tower.AddComponent<NativeScriptComponent>().Bind<Clockwork>();
                        Ref<Menu> menu = CreateRef<Menu>();
                        AppStates::Push(menu);
                        Game::RunFrame(0.0f);

                        const auto addStep = [&](Sequence& steps) {
                            if (end == End::Event)
                                steps.UntilEvent<LampLit>();
                            else
                                steps.AnimateValue(street, &Lamp::Light, 1.0f, { .Seconds = 10.0f });
                        };
                        bool isDone = false;
                        Sequence intro = isOfState ? menu->Start() : town.StartSequence();
                        if (isNested)
                            intro.Together([&](Sequence& all) { all.Together([&](Sequence& inner) { addStep(inner); inner.Wait(0.25f); }).Wait(beside); });
                        else if (beside > 0.0f)
                            intro.Together([&](Sequence& all) { addStep(all); all.Wait(beside); });
                        else
                            addStep(intro);
                        intro.Wait(0.5f).Do([&] { isDone = true; });
                        Game::RunFrame(0.25f);

                        const auto endStep = [&] {
                            if (end == End::Event)
                                Events::Send(LampLit());
                            else if (end == End::OtherAnimation)
                                town.AnimateValue(street, &Lamp::Light, 0.0f, { .Seconds = 0.0f });
                            else
                                town.RemoveEntity(street);
                        };
                        if (isInStep) {
                            tower.GetScript<Clockwork>()->InNextStep = endStep;
                            Game::RunFrame(1.0f);
                            CHECK_FALSE(isDone);
                        }
                        else {
                            endStep();
                        }

                        const bool waitsOn = !isInStep && beside > 0.25f;
                        if (waitsOn)
                            Game::RunFrame(0.25f);

                        Game::RunFrame(0.25f);
                        CHECK_FALSE(isDone);
                        Game::RunFrame(0.25f);
                        CHECK(isDone);
                    }
                }
            }
        }
    }

    TEST_CASE("In a long frame, a step with a delay begins at its time, in order with timers") {
        Night night;
        night.Calls.StartSequence().AnimateValue(night.Street, &Lamp::Light, 4.0f, { .Seconds = 1.0f, .Delay = 0.5f });
        night.Calls.After(0.25f, [&] { night.GetLamp().Light = 2.0f; });
        night.RunFrame(1.0f);
        CHECK(night.GetLamp().Light == 3.0f);
    }

    TEST_CASE("Finished by its own last value, OnDone comes before the steps that follow, and once") {
        Night night;
        Sequence intro;
        intro = night.Calls.StartSequence()
            .Animate([&](float part) { if (part == 1.0f) intro.Finish(); }, { .Seconds = 1.0f, .OnDone = night.Note('a') })
            .Do(night.Note('b'));
        night.RunFrame(1.0f);
        CHECK(night.Heard == "ab");
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("A function can stop or finish the sequence in the middle of its animation") {
        Night night;
        Sequence intro;
        bool finishes = false;
        SUBCASE("Stop") {}
        SUBCASE("Finish") { finishes = true; }

        intro = night.Calls.StartSequence().Animate([&](float) { finishes ? intro.Finish() : intro.Stop(); }, { .Seconds = 1.0f }).Do(night.Note('a'));
        night.RunFrame(0.5f);
        CHECK(night.Heard == (finishes ? "a" : ""));
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("ChangeSpeed goes on at once, with Seconds when they are over, and lasts no longer than the sequence") {
        Game game;
        Scene& town = *Scenes::GetCurrent();
        std::string heard;
        Sequence intro = town.StartSequence()
            .ChangeSpeed(0.5f)
            .Do([&] { heard += 'a'; })
            .ChangeSpeed(0.0f, { .Seconds = 1.0f })
            .Do([&] { heard += 'b'; })
            .Wait(1.0f);
        Game::RunFrame(0.0f);
        CHECK(heard == "a");
        CHECK(town.GetSpeed() == 0.0f);
        Game::RunFrame(0.75f);
        CHECK(heard == "a");
        Game::RunFrame(0.5f);
        Game::RunFrame(0.0f);
        CHECK(heard == "ab");
        CHECK(town.GetSpeed() == 0.5f);

        SUBCASE("Done") { Game::RunFrame(2.0f); }
        SUBCASE("Finished") { intro.Finish(); }

        CHECK_FALSE(intro.IsRunning());
        CHECK(town.GetSpeed() == 1.0f);
    }

    TEST_CASE("Its speed ends at once when the sequence is stopped, or when the script that started it goes") {
        Game game;
        Scene& town = *Scenes::GetCurrent();
        Entity guide = town.CreateEntity("Guide");
        guide.AddComponent<NativeScriptComponent>().Bind<Guide>();
        Game::RunFrame(0.0f);
        Sequence intro = guide.GetScript<Guide>()->Start().ChangeSpeed(0.5f).Wait(5.0f);
        Game::RunFrame(0.25f);
        CHECK(town.GetSpeed() == 0.5f);

        SUBCASE("Stopped") {
            intro.Stop();
            CHECK(town.GetSpeed() == 1.0f);
        }

        SUBCASE("The script goes") {
            guide.RemoveComponent<NativeScriptComponent>();
            Game::RunFrame(0.0f);
            CHECK(town.GetSpeed() == 1.0f);
        }

        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("The speeds of two sequences are multiplied, and each ends with its own") {
        Game game;
        Scene& town = *Scenes::GetCurrent();
        Sequence first = town.StartSequence({ .UsesAppTime = true }).ChangeSpeed(0.5f).Wait(1.0f);
        Sequence second = town.StartSequence({ .UsesAppTime = true }).ChangeSpeed(0.25f).Wait(2.0f);
        Game::RunFrame(0.5f);
        CHECK(town.GetSpeed() == 0.125f);

        SUBCASE("Done") {
            Game::RunFrame(0.5f);
            CHECK(town.GetSpeed() == 0.25f);
            Game::RunFrame(1.0f);
        }

        SUBCASE("Stopped, the later one first") {
            second.Stop();
            CHECK(town.GetSpeed() == 0.5f);
            first.Stop();
        }

        CHECK(town.GetSpeed() == 1.0f);
    }

    TEST_CASE("A speed of 0 before a step that needs time, and a speed as the last step, are a warning") {
        Game game;
        Scene& town = *Scenes::GetCurrent();
        WarningLog warnings;
        town.StartSequence().ChangeSpeed(0.0f).Wait(0.0f).Until([] { return true; }).Do([] {});
        town.StartSequence().ChangeSpeed(0.0f, { .Seconds = 1.0f }).Wait(1.0f);
        town.StartSequence({ .UsesAppTime = true }).ChangeSpeed(0.0f).Wait(1.0f);
        CHECK(warnings.Warnings.empty());

        Sequence frozen = town.StartSequence().ChangeSpeed(0.0f).Wait(1.0f).Animate([](float) {}, { .Seconds = 1.0f });
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Wait in a sequence never ends") != std::string::npos);
        frozen.Stop();

        town.StartSequence().Do([] {}).ChangeSpeed(0.5f);
        Game::RunFrame(0.0f);
        REQUIRE(warnings.Warnings.size() == 2);
        CHECK(warnings.Warnings[1].find("The last step of a sequence is ChangeSpeed") != std::string::npos);
    }

    TEST_CASE("The warning comes also when the step that needs time is added first, but runs at the same time or in a second round") {
        Game game;
        Scene& town = *Scenes::GetCurrent();
        WarningLog warnings;
        size_t warned = 1;

        SUBCASE("In the same Together") {
            town.StartSequence().Together([](Sequence& all) { all.Wait(1.0f).ChangeSpeed(0.0f); }).Until([] { return false; });
        }
        SUBCASE("In a Together within it") {
            town.StartSequence().Together([](Sequence& all) { all.Wait(1.0f).Together([](Sequence& inner) { inner.ChangeSpeed(0.0f); }); });
        }
        SUBCASE("In a second round") { town.StartSequence().Wait(1.0f).ChangeSpeed(0.0f).Do([] {}).Repeat(2); }
        SUBCASE("In a Together before that of the speed") {
            town.StartSequence().Together([](Sequence& all) { all.Wait(1.0f); }).Together([](Sequence& all) { all.ChangeSpeed(0.0f); }).Until([] { return false; });
            warned = 0;
        }
        SUBCASE("In the only round") {
            town.StartSequence().Wait(1.0f).ChangeSpeed(0.0f).Do([] {}).Repeat(1);
            warned = 0;
        }

        REQUIRE(warnings.Warnings.size() == warned);
        if (warned > 0)
            CHECK(warnings.Warnings[0].find("Wait in a sequence never ends") != std::string::npos);
    }

    TEST_CASE("What a step can't have is an error, and the sequence goes on") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>();
        AppStates::Push(menu);
        Game::RunFrame(0.0f);
        Entity hero = Scenes::GetCurrent()->CreateEntity("Hero");
        hero.AddComponent<MoverComponent2D>();

        ErrorLog errors;
        bool isDone = false;
        SUBCASE("The speed in a state") { menu->Start().ChangeSpeed(0.5f).Do([&] { isDone = true; }); }
        SUBCASE("A time of its own") { menu->Start().Animate([](float) {}, { .Seconds = 0.0f, .UsesAppTime = true }).Do([&] { isDone = true; }); }
        SUBCASE("No function") { menu->Start().Animate(nullptr, { .Seconds = 1.0f }).Do([&] { isDone = true; }); }
        SUBCASE("Not a number of times") { menu->Start().AnimateValue(hero, &TransformComponent::Scale, 2.0f, { .Seconds = 1.0f, .Times = 0 }).Do([&] { isDone = true; }); }
        SUBCASE("A mover") { menu->Start().AnimateValue(hero, &TransformComponent::Translation, 2.0f, { .Seconds = 1.0f }).Do([&] { isDone = true; }); }

        Game::RunFrame(0.0f);
        CHECK(errors.Errors.size() == 1);
        CHECK(isDone);
    }
}
