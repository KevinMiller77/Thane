#include <try_it/stations.h>

#include <array>

#include <sounds.h>
#include <try_it/controls.h>
#include <try_it/figure.h>
#include <try_it/scene_parts.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>

using namespace Thane;

namespace Demo {
    Str( EarRoom       );
    Str( PauseRoom     );
    Str( EmptyRoom     );

    Str( Source        );
    Str( Usual         );
    Str( InPause       );
    Str( WithSpeed     );

    Str( WorkshopTheme );
    Str( BoilerRoom    );
    Str( CaveRoom      );
    Str( WrenchSwing2  );
    Str( BarrelPutDown );
    Str( KeyPutDown    );

    static const std::vector<TryDevice> KeysStickMouse = { TryDevice::Keys, TryDevice::Stick, TryDevice::Mouse };
    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static Ref<SoundPlayer> MakePlayer(const std::string& name, bool isLoop, bool isSpatial = false) {
        return SoundPlayer::Create(AssetManager::Load<Sound>(name), isSpatial, isLoop, IsSilent() ? 0.0f : GetBalancedGain(name));
    }

    static void SetLoudness(SoundPlayer& player, float loudness) {
        player.SetGain(IsSilent() ? 0.0f : loudness * loudness * GetBalancedGain(player.GetSound().Get()->GetCodeName()));
    }

    static std::string DescribePlayer(const SoundPlayer& player) {
        return std::string(player.IsPlaying() ? "plays" : "is quiet") + ", " + DescribeNumber(player.GetPlayedSeconds()) + " of " + DescribeNumber(player.GetLengthSeconds()) + " seconds";
    }

    struct OneSound {
        Ref<SoundPlayer> Player;
        std::vector<Ref<SoundPlayer>> Crowd;

        TimeHandle Fade;
        float Loudness = 1.0f;
        float Pitch = 1.0f;
        bool IsLoop = false;

        void Take(const std::string& name) {
            Player = MakePlayer(name, IsLoop);
            Player->SetPitch(Pitch);
            SetLoudness(*Player, Loudness);
        }

        void FadeTo(StationPage& page, float to) {
            Fade.Stop();
            Fade = page.Animate([this, from = Loudness, to](float progress) {
                Loudness = from + (to - from) * progress;
                SetLoudness(*Player, Loudness);
            }, { .Seconds = 2.0f });
        }
    };

    static void BuildOneSound(StationPage& page, Panel& area) {
        static const std::vector<const char*> s_Names = { Str::WorkshopTheme, Str::WrenchSwing2, Str::BarrelPutDown, Str::KeyPutDown };

        const Ref<OneSound> sound = CreateRef<OneSound>();
        sound->Take(s_Names.front());
        page.OnLeave = [sound] { sound->Fade.Stop(); };

        Column& column = AddMiddleColumn(area);
        AddWords(column, [sound] { return Text("It " + DescribePlayer(*sound->Player) + "     Loudness " + DescribeNumber(sound->Loudness)); }, WordSize, WordColor);

        Row& choices = AddControlRow(column);
        AddChoiceFor(choices, "Sound", { "Music", "Wrench", "Barrel", "Key" }, [sound](size_t option) { sound->Take(s_Names[option]); });
        AddToggle(choices, "Loop", false, [sound](bool isOn) {
            sound->IsLoop = isOn;
            sound->Player->SetLoop(isOn);
        });

        Row& row = AddControlRow(column);
        AddButton(row, "Play", [sound] { sound->Player->Play(); });
        AddButton(row, "Stop", [sound] { sound->Player->Stop(); });
        AddButton(row, "Pause", [sound] { sound->Player->Pause(); });
        AddButton(row, "Resume", [sound] { sound->Player->Resume(); });

        Row& fades = AddControlRow(column);
        AddButton(fades, "Fade out", [sound, &page] { sound->FadeTo(page, 0.0f); });
        AddButton(fades, "Fade in", [sound, &page] { sound->FadeTo(page, 1.0f); });
        AddButton(fades, "20 at once", [sound] {
            for (int i = 0; i < 20; i++) {
                sound->Crowd.push_back(MakePlayer(sound->Player->GetSound().Get()->GetCodeName(), false));
                SetLoudness(*sound->Crowd.back(), sound->Loudness * 0.3f);
                sound->Crowd.back()->Play();
            }
        });
        AddButton(fades, "End those", [sound] { sound->Crowd.clear(); });

        Row& sliders = AddControlRow(column);
        AddSliderFor(sliders, "Loudness", 0.0f, 1.0f, 1.0f, [sound](float loudness) {
            sound->Fade.Stop();
            sound->Loudness = loudness;
            SetLoudness(*sound->Player, loudness);
        });
        AddSliderFor(sliders, "Pitch", 0.25f, 4.0f, 1.0f, [sound](float pitch) {
            sound->Pitch = pitch;
            sound->Player->SetPitch(pitch);
        });
    }

    static Entity AddSounding(Scene& scene, const std::string& name, const Vec3f& place, const Vec4f& color, const std::string& sound, bool isSpatial = false) {
        Entity source = AddBox(scene, name, place, color);
        SoundPlayerComponent& player = source.AddComponent<SoundPlayerComponent>();
        player.Player = MakePlayer(sound, true, isSpatial);
        player.PlayOnStart = true;

        return source;
    }

    static void BuildEarRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });
        AddSounding(scene, Str::Source, { 0.0f, 0.4f, 0.0f }, BlueColor, Str::WorkshopTheme, true);
        AddFigure(scene, { -3.0f, 0.0f, 0.0f }).AddComponent<AudioListenerComponent>().IsActiveListener = true;
    }

    static void BuildEars(StationPage& page, Panel& area) {
        Scenes::Switch(Str::EarRoom);
        const auto withSource = [](const std::function<void(Entity)>& change) {
            if (const Entity source = FindIn(Str::EarRoom, Str::Source))
                change(source);
        };

        Column& column = AddLowColumn(area);
        AddWords(column, [] {
            const Entity source = FindIn(Str::EarRoom, Str::Source);
            const Entity figure = FindIn(Str::EarRoom, Str::Figure);
            if (!source || !figure)
                return Text();

            const Vec3f way = source.GetWorldTransform().Translation - figure.GetWorldTransform().Translation;
            return Text("The blue box is " + DescribeNumber(Vec2f::Magnitude({ way.X, way.Y })) + " away, to your " + (way.X < 0.0f ? "left" : "right"));
        }, WordSize, WordColor);

        const Ref<TimeHandle> round = CreateRef<TimeHandle>();
        Row& row = AddControlRow(column);
        AddToggle(row, "Has a place", true, [withSource](bool isOn) { withSource([&](Entity source) { source.GetComponent<SoundPlayerComponent>().Player->SetSpatial(isOn); }); });
        AddToggle(row, "Goes round", false, [withSource, round](bool isOn) {
            round->Stop();
            withSource([&](Entity source) {
                const Path way({ { -7.0f, 0.4f, 0.0f }, { 0.0f, 2.0f, 0.0f }, { 7.0f, 0.4f, 0.0f }, { 0.0f, -1.6f, 0.0f } }, { .IsCurved = true, .IsClosed = true });
                if (isOn)
                    *round = source.GetScene()->MoveAlong(source, way, { .Speed = 4.0f, .Times = Forever });
            });
        });
        AddButton(row, "To the other side", [withSource] { withSource([](Entity source) { source.GetComponent<TransformComponent>().Translation.X *= -1.0f; }); });
        AddButton(row, "To the left end", [withSource] { withSource([](Entity source) { source.GetComponent<TransformComponent>().Translation = { -8.0f, 0.4f, 0.0f }; }); });
        AddButton(row, "Remove it and begin again", [] { Scenes::Reload(); });
    }

    static void BuildPauseRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddSounding(scene, Str::Usual, { -5.0f, 0.4f, 0.0f }, RedColor, Str::CaveRoom);
        AddSounding(scene, Str::InPause, { 0.0f, 0.4f, 0.0f }, GreenColor, Str::BoilerRoom).GetComponent<SoundPlayerComponent>().PlaysWhilePaused = true;
        AddSounding(scene, Str::WithSpeed, { 5.0f, 0.4f, 0.0f }, BlueColor, Str::WorkshopTheme).GetComponent<SoundPlayerComponent>().FollowsSpeed = true;
    }

    static void HearOnly(size_t option) {
        const std::array<const char*, 3> names = { Str::Usual, Str::InPause, Str::WithSpeed };
        for (size_t i = 0; i < names.size(); i++) {
            if (const Entity source = FindIn(Str::PauseRoom, names[i]))
                SetLoudness(*source.GetComponent<SoundPlayerComponent>().Player, option == 0 || option == i + 1 ? 1.0f : 0.0f);
        }
    }

    static void BuildSoundsInPause(StationPage& page, Panel& area) {
        Scenes::Switch(Str::PauseRoom);
        const Ref<SoundPlayer> own = MakePlayer(Str::WorkshopTheme, true);

        Column& column = AddLowColumn(area);
        for (const auto& [name, words] : { std::pair { Str::Usual, "Red, as usual: " }, std::pair { Str::InPause, "Green, plays in a pause: " }, std::pair { Str::WithSpeed, "Blue, follows the speed: " } }) {
            AddWords(column, [name = std::string(name), words = std::string(words)] {
                const Entity source = FindIn(Str::PauseRoom, name);
                return Text(words + (source ? DescribePlayer(*source.GetComponent<SoundPlayerComponent>().Player) : "is gone"));
            }, WordSize, WordColor);
        }
        AddWords(column, [own] { return Text("The game's own music: " + DescribePlayer(*own)); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddChoiceFor(row, "Hear", { "All", "Red", "Green", "Blue" }, HearOnly);
        AddToggle(row, "Pause", false, [&page](bool isOn) { page.PausesBelow = isOn; });
        AddToggle(row, "Own music", false, [own](bool isOn) {
            if (isOn)
                own->Play();
            else
                own->Stop();
        });

        const Ref<TimeHandle> change = CreateRef<TimeHandle>();
        Row& others = AddControlRow(column);
        AddSliderFor(others, "Speed", 0.0f, 3.0f, 1.0f, [change](float speed) {
            change->Stop();
            if (IsIn(Str::PauseRoom))
                *change = Scenes::GetCurrent()->ChangeSpeed(speed);
        });
        AddButton(others, "Another scene", [] { Scenes::Switch(IsIn(Str::PauseRoom) ? Str::EmptyRoom : Str::PauseRoom, { .Transition = CreateRef<FadeTransition>() }); });
    }

    static void BuildOutputs(StationPage& page, Panel& area) {
        const Ref<SoundPlayer> music = MakePlayer(Str::WorkshopTheme, true);
        const Ref<SoundPlayer> tick = MakePlayer(Str::KeyPutDown, false);
        const Ref<int> ticks = CreateRef<int>(0);
        music->Play();
        page.Every(1.0f, [tick, ticks] {
            tick->Play();
            ++*ticks;
        });

        Column& column = AddMiddleColumn(area);
        AddWords(column, [music] { return Text("The music " + DescribePlayer(*music)); }, 36.0f, WordColor);
        AddWords(column, [ticks] { return Text("Keys dropped: " + std::to_string(*ticks)); }, 36.0f, WordColor);
        AddButton(column, "Begin the music again", [music] { music->Play(); });
    }

    std::vector<SceneFunction> ListSoundScenes() {
        return {
            { Str::EarRoom, BuildEarRoom },
            { Str::PauseRoom, BuildPauseRoom },
            { Str::EmptyRoom, [](Scene& scene) { AddCamera(scene, { 0.12f, 0.06f, 0.1f, 1.0f }); } }
        };
    }

    StationPart MakeSoundStations() {
        return { "12. Sound", {
            { "OneSound", "One sound, and many",
              "Press everything while it plays, also quickly and twice. Drag both sliders from end to end.",
              "No click, crack or gap, also in a loop. Play begins at the start, Resume where it was. 20 at once are loud but clean.",
              KeysAndMouse, BuildOneSound },
            { "Ears", "A sound at a place",
              "Walk around the blue box with W A S D or the right stick. Then let it go round you. Headphones help.",
              "You hear it on the side where it is, and quieter when it is further away. It glides, and never jumps from ear to ear.",
              KeysStickMouse, BuildEars, StationBelow::Scene },
            { "SoundsInPause", "Sounds in a pause, in slow motion and in a switch",
              "Pause, change the speed and the scene, each with one color to hear. Also bring another app to the front.",
              "In a pause only green goes on. Only blue gets slower and lower, and at 0 it waits. In another scene all three are gone, the own music plays on.",
              KeysAndMouse, BuildSoundsInPause, StationBelow::Scene },
            { "Outputs", "Headphones pulled out, another output",
              "Plug headphones in and out, and choose another output in the system's settings, while this plays.",
              "The sound moves to the new output within a second or two. The seconds go on, and nothing has to be started again.",
              KeysAndMouse, BuildOutputs }
        } };
    }
}
