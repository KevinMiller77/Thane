#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include <Thane.h>

#include "silence.h"

using namespace Thane;

namespace {
    constexpr float s_Frame = 1.0f / 60.0f;

    struct Knocked {};

    struct Counts {
        int Created = 0;
        int Updated = 0;
        int Stepped = 0;
        int Heard = 0;
    };

    Counts s_Counts;

    class Counter : public NativeScript, public EventListener<Knocked> {
    protected:
        void OnCreate() override { s_Counts.Created++; }
        void OnUpdate(float ts) override { s_Counts.Updated++; }
        void OnFixedUpdate(float dt) override { s_Counts.Stepped++; }
        void OnEvent(const Knocked& knocked) override { s_Counts.Heard++; }
    };

    struct PausedScene {
        PausedScene() {
            s_Counts = {};
            AddCounter();
            Ball.AddComponent<MoverComponent2D>().Velocity = { 60.0f, 0.0f };
        }

        ~PausedScene() { Scene.OnStop(); }

        void AddCounter() { Scene.CreateEntity().AddComponent<NativeScriptComponent>().Bind<Counter>(); }

        void RunFrame() {
            Scene.OnFixedUpdateRuntime(s_Frame);
            Scene.OnUpdateRuntime(s_Frame);
        }

        float GetBallX() { return Ball.GetComponent<TransformComponent>().Translation.X; }

        Thane::Scene Scene = Thane::Scene(RenderPassSpecification());
        Entity Ball = Scene.CreateEntity();
    };
}

TEST_SUITE("Scene pause") {
    TEST_CASE("Scripts and movers stand still, but events are heard") {
        PausedScene game;
        game.Scene.OnPlay();
        game.RunFrame();
        float x = game.GetBallX();
        CHECK(x > 0.0f);

        game.Scene.SetPaused(true);
        game.RunFrame();
        Events::Send(Knocked {});
        CHECK(s_Counts.Updated == 1);
        CHECK(s_Counts.Stepped == 1);
        CHECK(s_Counts.Heard == 1);
        CHECK(game.GetBallX() == x);

        game.Scene.SetPaused(false);
        game.RunFrame();
        CHECK(s_Counts.Updated == 2);
        CHECK(game.GetBallX() > x);
    }

    TEST_CASE("The time of a scene stands still too") {
        PausedScene game;
        game.Scene.OnPlay();
        CHECK(game.Scene.GetSecondsPlayed() == 0.0f);

        game.RunFrame();
        game.RunFrame();
        CHECK(game.Scene.GetSecondsPlayed() == doctest::Approx(s_Frame * 2.0f));

        game.Scene.SetPaused(true);
        game.RunFrame();
        CHECK(game.Scene.GetSecondsPlayed() == doctest::Approx(s_Frame * 2.0f));
    }

    TEST_CASE("A script added in a pause starts after it") {
        PausedScene game;
        game.Scene.OnPlay();
        game.Scene.SetPaused(true);
        game.AddCounter();
        game.RunFrame();
        CHECK(s_Counts.Created == 1);

        game.Scene.SetPaused(false);
        game.RunFrame();
        CHECK(s_Counts.Created == 2);
    }

    TEST_CASE("A scene that begins paused creates its scripts and then waits") {
        PausedScene game;
        game.Scene.SetPaused(true);
        game.Scene.OnPlay();
        game.RunFrame();
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 0);
    }

    TEST_CASE("A scene that begins paused has its camera where it follows") {
        PausedScene game;
        game.Ball.GetComponent<TransformComponent>().Translation.X = 50.0f;

        Entity camera = game.Scene.CreateEntity();
        camera.AddComponent<CameraComponent>();
        camera.AddComponent<CameraFollowComponent2D>(game.Ball);

        game.Scene.SetPaused(true);
        game.Scene.OnPlay();
        CHECK(camera.GetComponent<TransformComponent>().Translation.X == 50.0f);
    }

    TEST_CASE("Sounds wait, except those that play while paused") {
        Speakers speakers;
        TempFolder folder;
        Ref<Sound> silence = MakeSilence(folder);
        PausedScene game;

        auto addSound = [&](bool playsWhilePaused) {
            auto& sound = game.Scene.CreateEntity().AddComponent<SoundPlayerComponent>();
            sound.Player = SoundPlayer::Create(silence, false, true, 0.0f);
            sound.PlayOnStart = true;
            sound.PlaysWhilePaused = playsWhilePaused;
            return sound.Player;
        };

        Ref<SoundPlayer> steps = addSound(false);
        Ref<SoundPlayer> music = addSound(true);
        Ref<SoundPlayer> stopped = addSound(false);
        Ref<SoundPlayer> radio = addSound(false);
        game.Scene.OnPlay();
        stopped->Stop();
        radio->Pause();

        for (int visit = 0; visit < 2; visit++) {
            game.Scene.SetPaused(true);
            CHECK_FALSE(steps->IsPlaying());
            CHECK(music->IsPlaying());

            game.Scene.SetPaused(false);
            CHECK(steps->IsPlaying());
            CHECK_FALSE(stopped->IsPlaying());
            CHECK_FALSE(radio->IsPlaying());
        }

        radio->Resume();
        CHECK(radio->IsPlaying());

        game.Scene.SetPaused(true);
        Ref<SoundPlayer> menuMusic = addSound(true), bird = addSound(false);
        game.RunFrame();
        CHECK(menuMusic->IsPlaying());
        CHECK_FALSE(bird->IsPlaying());

        game.Scene.SetPaused(false);
        game.RunFrame();
        CHECK(menuMusic->IsPlaying());
        CHECK(bird->IsPlaying());
    }

    TEST_CASE("A new scene in a pause starts only the sounds that play while paused") {
        Speakers speakers;
        TempFolder folder;
        Ref<Sound> silence = MakeSilence(folder);
        PausedScene game;
        auto& sound = game.Ball.AddComponent<SoundPlayerComponent>();
        sound.Player = SoundPlayer::Create(silence, false, true, 0.0f);
        sound.PlayOnStart = true;

        game.Scene.SetPaused(true);
        game.Scene.OnPlay();
        CHECK_FALSE(sound.Player->IsPlaying());

        game.Scene.SetPaused(false);
        game.RunFrame();
        CHECK(sound.Player->IsPlaying());
    }

    TEST_CASE("A paused sound goes on from the same spot, unless it was stopped") {
        Speakers speakers;
        TempFolder folder;
        Ref<SoundPlayer> player = SoundPlayer::Create(MakeSilence(folder), false, true, 0.0f);
        player->Play();
        for (int i = 0; i < 100 && player->GetPlayedSeconds() == 0.0f; i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));

        player->Pause();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        float paused = player->GetPlayedSeconds();
        player->Resume();
        CHECK(player->IsPlaying());
        CHECK(player->GetPlayedSeconds() >= paused);

        player->Pause();
        player->Stop();
        player->Resume();
        CHECK_FALSE(player->IsPlaying());
    }
}
