#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include <Thane.h>

#include "silence.h"

using namespace Thane;

namespace {
    constexpr float s_Frame = 1.0f / 60.0f;

    void Wait(int milliseconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }

    void WaitUntilPlayed(const Ref<SoundPlayer>& player, float seconds) {
        for (int i = 0; i < 200 && player->GetPlayedSeconds() < seconds; i++)
            Wait(10);

        REQUIRE(player->GetPlayedSeconds() >= seconds);
    }

    bool StandsStill(const Ref<SoundPlayer>& player) {
        Wait(50);
        float played = player->GetPlayedSeconds();
        Wait(50);
        return player->GetPlayedSeconds() == played;
    }

    struct SoundScene {
        SoundScene() { Scene.OnPlay(); }
        ~SoundScene() { Scene.OnStop(); }

        SoundPlayerComponent& Add(bool followsSpeed, bool loop = true) {
            Added = Scene.CreateEntity();
            auto& sound = Added.AddComponent<SoundPlayerComponent>();
            sound.Player = SoundPlayer::Create(Silence, false, loop, 0.0f, 1.5f);
            sound.PlayOnStart = true;
            sound.FollowsSpeed = followsSpeed;
            return sound;
        }

        void RunFrame() { Scene.OnUpdateRuntime(s_Frame); }

        Speakers Output;
        TempFolder Folder;
        Ref<Sound> Silence = MakeSilence(Folder);
        Thane::Scene Scene = Thane::Scene(RenderPassSpecification());
        Entity Added;
    };
}

TEST_SUITE("Sound speed") {
    TEST_CASE("A sound that follows the speed is slower, and others aren't") {
        CHECK_FALSE(SoundPlayerComponent().FollowsSpeed);

        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        Ref<SoundPlayer> music = game.Add(false).Player;
        TimeHandle slow = game.Scene.ChangeSpeed(0.25f);
        game.RunFrame();
        game.RunFrame();
        WaitUntilPlayed(music, 0.4f);

        CHECK(engine->IsPlaying());
        CHECK(engine->GetPlayedSeconds() > 0.0f);
        CHECK(engine->GetPlayedSeconds() <= music->GetPlayedSeconds() * 0.6f);
        CHECK(engine->GetPitch() == 1.5f);

        slow.Stop();
        game.RunFrame();
        Wait(50);
        float engineBefore = engine->GetPlayedSeconds();
        float musicBefore = music->GetPlayedSeconds();
        WaitUntilPlayed(music, musicBefore + 0.6f);
        CHECK(engine->GetPlayedSeconds() - engineBefore >= (music->GetPlayedSeconds() - musicBefore) * 0.6f);
    }

    TEST_CASE("At 0 it is silent, and then goes on from the same spot") {
        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        Ref<SoundPlayer> music = game.Add(false).Player;
        Ref<SoundPlayer> stopped = game.Add(true).Player;
        game.RunFrame();
        WaitUntilPlayed(engine, 0.1f);

        TimeHandle freeze = game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        CHECK(StandsStill(engine));
        CHECK_FALSE(StandsStill(music));
        stopped->Stop();

        float played = engine->GetPlayedSeconds();
        REQUIRE(played >= 0.1f);
        freeze.Stop();
        game.RunFrame();
        CHECK(engine->GetPlayedSeconds() >= played);
        CHECK_FALSE(StandsStill(engine));
        CHECK_FALSE(stopped->IsPlaying());
    }

    TEST_CASE("It follows the speed of its own entity") {
        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        game.Added.AddComponent<SpeedComponent>(0.0f);
        Ref<SoundPlayer> other = game.Add(true).Player;
        game.RunFrame();
        WaitUntilPlayed(other, 0.1f);
        CHECK(StandsStill(engine));
    }

    TEST_CASE("In a frozen scene the sound of who ignores that goes on") {
        SoundScene game;
        Ref<SoundPlayer> hero = game.Add(true).Player;
        game.Added.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        Ref<SoundPlayer> other = game.Add(true).Player;
        game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        WaitUntilPlayed(hero, 0.1f);
        CHECK(StandsStill(other));
        CHECK_FALSE(StandsStill(hero));
    }

    TEST_CASE("A frozen sound isn't over, so it counts as playing") {
        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        game.RunFrame();
        game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        CHECK(engine->IsPlaying());

        engine->Pause();
        CHECK_FALSE(engine->IsPlaying());
        engine->Resume();
        CHECK(engine->IsPlaying());
        engine->Stop();
        CHECK_FALSE(engine->IsPlaying());

        SoundPlayer empty;
        empty.SetSpeed(0.0f);
        empty.Play();
        CHECK_FALSE(empty.IsPlaying());
    }

    TEST_CASE("A sound that is over doesn't play again after a freeze") {
        SoundScene game;
        SoundPlayerComponent& shot = game.Add(true, false);
        shot.Player->SetPitch(50.0f);
        game.RunFrame();
        for (int i = 0; i < 200 && shot.Player->IsPlaying(); i++)
            Wait(10);
        REQUIRE_FALSE(shot.Player->IsPlaying());

        TimeHandle freeze = game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        CHECK_FALSE(shot.Player->IsPlaying());
        freeze.Stop();
        game.RunFrame();
        CHECK_FALSE(shot.Player->IsPlaying());
    }

    TEST_CASE("A sound that is over plays again if the game wants it to, also in a freeze after a pause") {
        SoundScene game;
        Ref<SoundPlayer> shot = game.Add(true, false).Player;
        shot->SetPitch(50.0f);
        game.RunFrame();
        shot->Pause();
        shot->Resume();
        for (int i = 0; i < 200 && shot->IsPlaying(); i++)
            Wait(10);
        REQUIRE_FALSE(shot->IsPlaying());

        TimeHandle freeze = game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        shot->Play();
        CHECK(shot->IsPlaying());

        shot->SetPitch(1.0f);
        freeze.Stop();
        game.RunFrame();
        WaitUntilPlayed(shot, 0.01f);
        CHECK(shot->IsPlaying());
        CHECK(shot->GetPlayedSeconds() < shot->GetLengthSeconds() * 0.9f);
    }

    TEST_CASE("A pitch that is set in slow motion or a freeze is multiplied with the speed") {
        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        Ref<SoundPlayer> music = game.Add(false).Player;
        TimeHandle freeze = game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        game.RunFrame();
        engine->SetPitch(3.0f);
        CHECK(StandsStill(engine));

        freeze.Stop();
        game.Scene.ChangeSpeed(0.25f);
        game.RunFrame();
        engine->SetPitch(1.5f);
        CHECK(engine->GetPitch() == 1.5f);

        float engineBefore = engine->GetPlayedSeconds();
        float musicBefore = music->GetPlayedSeconds();
        WaitUntilPlayed(music, musicBefore + 0.4f);
        CHECK(engine->GetPlayedSeconds() > engineBefore);
        CHECK(engine->GetPlayedSeconds() - engineBefore <= (music->GetPlayedSeconds() - musicBefore) * 0.6f);
    }

    TEST_CASE("A speed that is too small to hear is silent, and a huge one still plays") {
        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        game.RunFrame();
        WaitUntilPlayed(engine, 0.05f);

        TimeHandle tiny = game.Scene.ChangeSpeed(0.0000001f);
        game.RunFrame();
        CHECK(StandsStill(engine));
        CHECK(engine->IsPlaying());

        tiny.Stop();
        game.Scene.ChangeSpeed(1000000.0f);
        game.RunFrame();
        CHECK(engine->IsPlaying());
        CHECK_FALSE(StandsStill(engine));
    }

    TEST_CASE("What starts to play at 0 is heard when time goes on") {
        SoundScene game;
        TimeHandle freeze = game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        Ref<SoundPlayer> isNew = game.Add(true).Player;
        game.RunFrame();
        game.RunFrame();
        CHECK(StandsStill(isNew));
        CHECK(isNew->GetPlayedSeconds() == 0.0f);

        freeze.Stop();
        game.RunFrame();
        WaitUntilPlayed(isNew, 0.01f);
    }

    TEST_CASE("A pause during a freeze changes nothing: silent until both are over") {
        SoundScene game;
        Ref<SoundPlayer> engine = game.Add(true).Player;
        game.RunFrame();
        TimeHandle freeze = game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();

        game.Scene.SetPaused(true);
        game.RunFrame();
        game.Scene.SetPaused(false);
        game.RunFrame();
        CHECK(StandsStill(engine));

        freeze.Stop();
        game.Scene.SetPaused(true);
        game.RunFrame();
        CHECK(StandsStill(engine));

        game.Scene.SetPaused(false);
        game.RunFrame();
        CHECK_FALSE(StandsStill(engine));
    }

    TEST_CASE("A sound that no longer follows the speed goes on") {
        SoundScene game;
        SoundPlayerComponent& engine = game.Add(true);
        game.RunFrame();
        game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        CHECK(StandsStill(engine.Player));

        engine.FollowsSpeed = false;
        game.RunFrame();
        CHECK_FALSE(StandsStill(engine.Player));
    }

    TEST_CASE("A player that a game keeps after its scene or entity has the usual speed again, and so has a scene that is played again") {
        SoundScene game;
        Ref<SoundPlayer> ofScene = game.Add(true).Player;
        Ref<SoundPlayer> ofCar = game.Add(true).Player;
        game.Scene.ChangeSpeed(0.0f);
        game.RunFrame();
        game.RunFrame();

        game.Scene.RemoveEntity(game.Added);
        ofCar->Play();
        WaitUntilPlayed(ofCar, 0.01f);

        game.Scene.OnStop();
        CHECK_FALSE(ofScene->IsPlaying());
        ofScene->Play();
        WaitUntilPlayed(ofScene, 0.01f);

        ofScene->Stop();
        game.Scene.OnPlay();
        WaitUntilPlayed(ofScene, 0.01f);
    }
}
