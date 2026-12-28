#include <sounds.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <vector>

#include <Utils/FileIO.h>
#include <opening.h>
#include <places.h>
#include <save_files.h>

using namespace Thane;

namespace Demo {
    Str( Step  );
    Str( Swing );

    Str( WrenchSwing   );
    Str( HeroEffort    );
    Str( FootstepWood  );
    Str( FootstepMetal );

    Str( RoomChange    );
    Str( WorkshopTheme );
    Str( WorkshopRoom  );
    Str( CaveRoom      );
    Str( FarClank      );
    Str( WaterDrip     );
    Str( SteamPuff     );

    Str( Master  );
    Str( Music   );
    Str( Effects );

    static constexpr char VolumesFile[] = "Volumes.yaml";

    struct RoomAir {
        std::string Loop;
        std::string FarSound;
    };

    static constexpr float AirFadeSeconds = 0.5f;
    static constexpr float FriendGain = 0.4f;
    static constexpr float EffortChance = 0.35f;

    static constexpr float ShortestWait = 6.0f;
    static constexpr float LongestWait = 15.0f;

    static constexpr uint32_t PlanksLayer = 1;

    static const std::map<std::string, int> Takes = {
        { Str::WrenchSwing, 3 }, { Str::FootstepWood, 4 }, { Str::FootstepMetal, 4 }, { Str::FarClank, 3 }, { Str::WaterDrip, 3 }, { Str::SteamPuff, 3 }
    };

    static const std::map<std::string, RoomAir> Airs = {
        { Str::Workshop, { Str::WorkshopRoom, Str::FarClank } }, { Str::Cave, { Str::CaveRoom, Str::WaterDrip } }, { Str::BoilerRoom, { Str::BoilerRoom, Str::SteamPuff } }
    };

    static std::vector<Ref<SoundPlayer>> s_Playing;
    static std::map<std::string, int> s_LastTakes;
    static RandomGenerator s_Random;
    static bool s_IsSilent = false;

    static std::map<Volume, float> s_Volumes = { { Volume::Master, 1.0f }, { Volume::Music, 1.0f }, { Volume::Effects, 1.0f } };
    static const std::map<Volume, std::string> VolumeNames = { { Volume::Master, Str::Master }, { Volume::Music, Str::Music }, { Volume::Effects, Str::Effects } };

    // Ears hear steps of a slider as even when its value is squared
    static float GetGain(const std::string& sound, Volume kind) {
        const float volume = s_Volumes[Volume::Master] * s_Volumes[kind];
        return s_IsSilent ? 0.0f : GetBalancedGain(sound) * volume * volume;
    }

    // Never the same take twice in a row
    static std::string PickTake(const std::string& name) {
        const auto takes = Takes.find(name);
        if (takes == Takes.end())
            return name;

        int& last = s_LastTakes[name];
        int take = last == 0 ? s_Random.Int(1, takes->second) : s_Random.Int(1, takes->second - 1);
        if (last != 0 && take >= last)
            take++;

        last = take;
        return name + std::to_string(take);
    }

    static Ref<SoundPlayer> StartSound(const std::string& name, Volume kind, float gain, bool loop) {
        if (s_IsSilent)
            LOG_INF("[Demo] Sound: %s\n", name.c_str());

        Ref<SoundPlayer> player = SoundPlayer::Create(AssetManager::Load<Sound>(name), false, loop, gain * GetGain(name, kind));
        player->Play();

        return player;
    }

    static bool IsOnPlanks(Entity person) {
        Entity map = FindByName(Scenes::GetCurrentName() + "Planks");
        if (!map)
            return false;

        const Vec2f way = GetPlace(person) - GetPlace(map);
        const TileMap& planks = *map.GetComponent<TileMapComponent>().Map.Get();
        if (way.X < 0.0f || way.Y > 0.0f || way.X >= planks.GetWidth() || -way.Y >= planks.GetHeight())
            return false;

        return planks.GetTile(PlanksLayer, (uint32_t)way.X, (uint32_t)-way.Y) != TileMap::Empty;
    }

    // Things name the sound itself, people only say what they do
    void SoundOnNotify::OnNotify(const std::string& name) {
        const float gain = GetEntity().GetName() == Str::Friend ? FriendGain : 1.0f;

        if (name == Str::Step) {
            PlaySound(IsOnPlanks(GetEntity()) ? Str::FootstepWood : Str::FootstepMetal, gain);
        } else if (name == Str::Swing) {
            PlaySound(Str::WrenchSwing, gain);
            if (s_Random.Float() < EffortChance)
                PlaySound(Str::HeroEffort, gain);
        } else if (GetEntity().HasComponent<Openable>()) {
            PlaySound(name, gain);
        }
    }

    void RoomSounds::OnUpdate(float ts) {
        if (!m_Music)
            m_Music = StartSound(Str::WorkshopTheme, Volume::Music, 1.0f, true);
        m_Music->SetGain(GetGain(Str::WorkshopTheme, Volume::Music));

        const bool isSwitching = Scenes::IsSwitching();
        if (isSwitching && !m_WasSwitching)
            PlaySound(Str::RoomChange);
        m_WasSwitching = isSwitching;

        if (Scenes::GetCurrentName() != m_Room)
            EnterRoom(Scenes::GetCurrentName());
        if (!m_Air)
            return;

        const float change = ts / AirFadeSeconds;
        m_AirLevel = std::clamp(m_AirLevel + (isSwitching ? -change : change), 0.0f, 1.0f);
        m_Air->SetGain(m_AirLevel * GetGain(Airs.at(m_Room).Loop, Volume::Effects));

        m_NextFarSound -= ts;
        if (m_NextFarSound < 0.0f && !isSwitching) {
            PlaySound(Airs.at(m_Room).FarSound);
            m_NextFarSound = s_Random.Float(ShortestWait, LongestWait);
        }
    }

    void RoomSounds::EnterRoom(const std::string& room) {
        m_Room = room;
        m_AirLevel = 0.0f;
        m_NextFarSound = s_Random.Float(ShortestWait, LongestWait);

        const auto air = Airs.find(room);
        m_Air = air == Airs.end() ? nullptr : StartSound(air->second.Loop, Volume::Effects, 0.0f, true);
    }

    void RoomSounds::Stop() {
        m_Music = m_Air = nullptr;
        m_Room.clear();
    }

    void RegisterSounds() {
        RegisterTypes<SoundOnNotify>();
    }

    void SetSilent(bool isSilent) {
        s_IsSilent = isSilent;
    }

    bool IsSilent() {
        return s_IsSilent;
    }

    float GetVolume(Volume kind) {
        return s_Volumes[kind];
    }

    void SetVolume(Volume kind, float volume) {
        s_Volumes[kind] = std::clamp(volume, 0.0f, 1.0f);
    }

    static std::filesystem::path GetVolumesFile() {
        return GetSaveFile(Str::Demo).parent_path() / VolumesFile;
    }

    void LoadVolumes() {
        std::string text;
        if (!std::filesystem::exists(GetVolumesFile()) || !LoadFile(GetVolumesFile(), text))
            return;

        try {
            const Variables saved = Variables::Load(YAML::Load(text));
            for (const auto& [kind, name] : VolumeNames)
                SetVolume(kind, saved.Get(name, 1.0f));
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Demo] %s can't be read: %s\n", VolumesFile, error.what());
        }
    }

    void SaveVolumes() {
        Variables values;
        for (const auto& [kind, name] : VolumeNames)
            values.Set(name, s_Volumes[kind]);

        std::error_code error;
        std::filesystem::create_directories(GetVolumesFile().parent_path(), error);
        SaveFile(GetVolumesFile(), YAML::Dump(values.Save()));
    }

    void PlaySound(const std::string& name, float gain) {
        std::erase_if(s_Playing, [](const Ref<SoundPlayer>& player) { return !player->IsPlaying(); });
        s_Playing.push_back(StartSound(PickTake(name), Volume::Effects, gain, false));
    }

    void StopSounds() {
        s_Playing.clear();
    }
}
