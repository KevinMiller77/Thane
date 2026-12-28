#include <director.h>
#include <show_things.h>
#include <sounds.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Sounds[] = "25. Sound";
    }

    Str( ShowSounds     );

    Str( WorkshopTheme  );
    Str( BarrelPutDown  );

    Str( Needle         );
    Str( Loudness       );
    Str( Usual          );
    Str( WhilePaused    );
    Str( WithSpeed      );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 5.0f;
    static constexpr float NeedleStart = -6.0f;

    // In a hidden run nobody can hear it, but the numbers still say what it does
    static float GetGain(float loudness) {
        static constexpr float Unheard = 0.0001f;
        return loudness * (IsSilent() ? Unheard : 0.5f);
    }

    static Ref<SoundPlayer> MakePlayer(const std::string& name, bool isLoop) {
        return SoundPlayer::Create(AssetManager::Load<Sound>(name), false, isLoop, GetGain(1.0f));
    }

    static void PlaceNeedle(const std::string& name, float seconds) {
        const Entity needle = FindByName(name);
        Place(needle, { NeedleStart + seconds, GetPlace(needle).Y });
    }

    struct HeardSounds {
        Ref<SoundPlayer> Music;
        Ref<SoundPlayer> Clang;
        Ref<SoundPlayer> Looped;
        std::weak_ptr<SoundPlayer> OfRemoved;

        float Before = 0.0f;
        std::map<std::string, float> BeforeOf;
        std::map<std::string, float> WayOf;
        float PausedFor = 0.0f;
    };

    static float GetPlayed(const std::string& name) {
        return FindByName(name).GetComponent<SoundPlayerComponent>().Player->GetPlayedSeconds();
    }

    static const std::vector<std::string> Players = { Str::Usual, Str::WhilePaused, Str::WithSpeed };

    static void Remember(HeardSounds& sounds) {
        for (const std::string& name : Players)
            sounds.BeforeOf[name] = GetPlayed(name);
    }

    static void Measure(HeardSounds& sounds) {
        for (const std::string& name : Players)
            sounds.WayOf[name] = GetPlayed(name) - sounds.BeforeOf[name];
    }

    // Pauses the scene for a second, and measures how far each sound came meanwhile
    class QuietPause : public AppState {
    public:
        QuietPause(const Ref<HeardSounds>& sounds) : AppState("QuietPause"), m_Sounds(sounds) {
            PausesBelow = true;
        }

        void OnAttach() override {
            Label& words = AddScreen("Pause").Add<Label>("Pause");
            words.Place = Place::Center;
            words.Size = 60.0f;
        }

        void OnUpdate(float ts) override {
            if (m_Sounds->PausedFor == 0.0f)
                Remember(*m_Sounds);

            m_Sounds->PausedFor += ts;
            Measure(*m_Sounds);
            if (m_Sounds->PausedFor >= 1.0f)
                Close();
        }

    private:
        Ref<HeardSounds> m_Sounds;
    };

    void Director::WriteSounds() {
        const Ref<HeardSounds> sounds = CreateRef<HeardSounds>();
        OpenScene({ Titles::Sounds, "Sounds, as far as a program can judge them. Each needle is as far as its sound.", "scenes/Show/ShowSounds.thicket" }, Str::ShowSounds);
        WriteOneSound(sounds);
        WriteFading(sounds);
        WriteSoundsOfThings(sounds);
    }

    void Director::WriteOneSound(const Ref<HeardSounds>& sounds) {
        const auto watch = [this, sounds](const Words& words, float seconds) {
            WaitFor(words, seconds, [sounds] {
                PlaceNeedle(Str::Needle, sounds->Music->GetPlayedSeconds());
                return false;
            });
        };

        const Words play = { Titles::Sounds, "The music plays for a second. The needle has to be a second further.", "player->Play();" };
        Do(play, 0.0f, [sounds] {
            sounds->Music = MakePlayer(Str::WorkshopTheme, false);
            sounds->Music->Play();
        });
        watch(play, 1.0f);
        Check(play, 0.0f, "After a second it is a second in", [sounds] { return sounds->Music->IsPlaying() && IsNear(sounds->Music->GetPlayedSeconds(), 1.0f, 0.2f); });

        const Words pause = { Titles::Sounds, "It is paused. The needle stands still, and goes on from there.", "player->Pause();   player->Resume();" };
        Do(pause, 0.0f, [sounds] { sounds->Music->Pause(); });
        watch(pause, 0.2f);
        Do(pause, 0.0f, [sounds] { sounds->Before = sounds->Music->GetPlayedSeconds(); });
        watch(pause, 0.8f);
        Check(pause, ReadSeconds, "Paused, it stands still", [sounds] { return !sounds->Music->IsPlaying() && sounds->Before > 0.8f && sounds->Music->GetPlayedSeconds() == sounds->Before; });
        Do(pause, 0.0f, [sounds] { sounds->Music->Resume(); });
        watch(pause, 0.6f);
        Check(pause, 0.0f, "Then it goes on where it was", [sounds] { return sounds->Music->IsPlaying() && IsNear(sounds->Music->GetPlayedSeconds() - sounds->Before, 0.6f, 0.2f); });

        const Words pitch = { Titles::Sounds, "Twice as high is twice as fast, so in one second the needle goes two.", "player->SetPitch( 2.0f );" };
        Do(pitch, 0.0f, [sounds] {
            sounds->Before = sounds->Music->GetPlayedSeconds();
            sounds->Music->SetPitch(2.0f);
        });
        watch(pitch, 1.0f);
        Check(pitch, 0.0f, "Pitch 2 plays twice as fast", [sounds] { return IsNear(sounds->Music->GetPlayedSeconds() - sounds->Before, 2.0f, 0.3f); });

        const Words stop = { Titles::Sounds, "Stopped, it is back at its start.", "player->Stop();" };
        Do(stop, 0.0f, [sounds] {
            sounds->Music->SetPitch(1.0f);
            sounds->Music->Stop();
        });
        watch(stop, 0.3f);
        Check(stop, ReadSeconds, "Stopped, it is back at the start", [sounds] { return !sounds->Music->IsPlaying() && sounds->Music->GetPlayedSeconds() == 0.0f; });

        const Words end = { Titles::Sounds, "A barrel is put down, once and in a loop. The first ends by itself, the second goes on.", "player->SetLoop( true );" };
        Do(end, 0.0f, [sounds] {
            sounds->Clang = MakePlayer(Str::BarrelPutDown, false);
            sounds->Looped = MakePlayer(Str::BarrelPutDown, true);
            sounds->Clang->Play();
            sounds->Looped->Play();
        });
        Watch(end, 0.1f);
        Check(end, 0.0f, "Both play", [sounds] { return sounds->Clang->GetLengthSeconds() > 0.2f && sounds->Clang->IsPlaying() && sounds->Looped->IsPlaying(); });
        const Ref<float> waited = CreateRef<float>(0.0f);
        WaitFor(end, MostSeconds, [this, sounds, waited] {
            *waited = m_StepTime;
            return *waited > sounds->Clang->GetLengthSeconds() + 0.3f;
        });
        Check(end, ReadSeconds, "One ends by itself, the loop doesn't", [sounds] { return !sounds->Clang->IsPlaying() && sounds->Looped->IsPlaying(); });
        Do(end, 0.0f, [sounds] { sounds->Looped->Stop(); });
    }

    void Director::WriteFading(const Ref<HeardSounds>& sounds) {
        const Words fade = { Titles::Sounds, "The music fades out over two seconds. The green box is as large as it is loud.", "scene.Animate( [player]( float part ) { player->SetGain( 1 - part ); }, { .Seconds = 2.0f } );" };
        const Ref<float> halfway = CreateRef<float>(0.0f);
        Do(fade, 0.0f, [sounds] {
            sounds->Music->Play();
            Scenes::GetCurrent()->Animate([player = sounds->Music](float part) {
                player->SetGain(GetGain(1.0f - part));
                FindByName(Str::Loudness).GetComponent<TransformComponent>().Scale = Vec3f(2.0f * (1.0f - part), 2.0f * (1.0f - part), 1.0f);
            }, { .Seconds = 2.0f, .OnDone = [player = sounds->Music] { player->Stop(); } });
        });
        Watch(fade, 1.0f);
        Do(fade, 0.0f, [sounds, halfway] { *halfway = sounds->Music->GetGain() / GetGain(1.0f); });
        Check(fade, 0.0f, "Halfway it is half as loud", [sounds, halfway] { return sounds->Music->IsPlaying() && IsNear(*halfway, 0.5f, 0.06f); });
        Watch(fade, 1.3f);
        Check(fade, ReadSeconds, "At the end it is silent, and stopped", [sounds] { return sounds->Music->GetGain() == 0.0f && !sounds->Music->IsPlaying(); });
    }

    void Director::WriteSoundsOfThings(const Ref<HeardSounds>& sounds) {
        const Words things = { Titles::Sounds, "Three things of the scene hum. The game is paused for a second: only the middle one may go on.", "sound.PlaysWhilePaused = true;" };
        const auto watch = [this](const Words& words, float seconds) {
            WaitFor(words, seconds, [] {
                for (const std::string& name : Players)
                    PlaceNeedle(name, GetPlayed(name));
                return false;
            });
        };

        Do(things, 0.0f, [] {
            for (const std::string& name : Players) {
                Entity thing = FindByName(name);
                SoundPlayerComponent& sound = thing.AddComponent<SoundPlayerComponent>();
                sound.Player = MakePlayer(Str::WorkshopTheme, true);
                sound.PlayOnStart = true;
                sound.PlaysWhilePaused = name == Str::WhilePaused;
                sound.FollowsSpeed = name == Str::WithSpeed;
            }
        });
        watch(things, 0.5f);
        Check(things, 0.0f, "They begin by themselves", [] { return std::ranges::all_of(Players, [](const std::string& name) { return GetPlayed(name) > 0.2f; }); });
        Do(things, 0.0f, [sounds] {
            sounds->PausedFor = 0.0f;
            AppStates::Push(CreateRef<QuietPause>(sounds));
        });
        WaitFor(things, MostSeconds, [sounds] { return sounds->PausedFor >= 1.0f; });
        Check(things, ReadSeconds, "In a pause only one goes on", [sounds] {
            return sounds->WayOf[Str::Usual] < 0.1f && sounds->WayOf[Str::WithSpeed] < 0.1f && IsNear(sounds->WayOf[Str::WhilePaused], 1.0f, 0.2f);
        });

        const Words slow = { Titles::Sounds, "Slow motion, half as fast. Only the lowest one follows it, and is lower too.", "sound.FollowsSpeed = true;" };
        Do(slow, 0.0f, [sounds] {
            Scenes::GetCurrent()->ChangeSpeed(0.5f, { .Seconds = 1.1f });
            Remember(*sounds);
        });
        watch(slow, 1.0f);
        Do(slow, 0.0f, [sounds] { Measure(*sounds); });
        Check(slow, ReadSeconds, "In slow motion only one is slower", [sounds] { return IsNear(sounds->WayOf[Str::Usual], 1.0f, 0.2f) && IsNear(sounds->WayOf[Str::WithSpeed], 0.5f, 0.15f); });

        const Words gone = { Titles::Sounds, "The first thing is removed. Its sound goes with it.", "scene.RemoveEntity( thing );" };
        Do(gone, 0.0f, [sounds] {
            sounds->OfRemoved = FindByName(Str::Usual).GetComponent<SoundPlayerComponent>().Player;
            Scenes::GetCurrent()->RemoveEntity(FindByName(Str::Usual));
        });
        Watch(gone, 0.2f);
        Check(gone, ReadSeconds, "Who is removed is silent", [sounds] { return sounds->OfRemoved.expired() && FindByName(Str::WithSpeed).GetComponent<SoundPlayerComponent>().Player->IsPlaying(); });
        Do(gone, 0.0f, [sounds] { *sounds = {}; });
    }
}
