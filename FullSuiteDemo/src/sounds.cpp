#include <sounds.h>

#include <algorithm>
#include <map>
#include <vector>

#include <opening.h>
#include <places.h>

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

    struct RoomAir {
        std::string Loop;
        std::string FarSound;
    };

    static constexpr float MusicGain = 0.35f;
    static constexpr float AirGain = 0.8f;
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

    static Ref<SoundPlayer> StartSound(const std::string& name, float gain, bool loop) {
        if (s_IsSilent)
            LOG_INF("[Demo] Sound: %s\n", name.c_str());

        Ref<SoundPlayer> player = SoundPlayer::Create(AssetManager::Load<Sound>(name), false, loop, s_IsSilent ? 0.0f : gain);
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
            m_Music = StartSound(Str::WorkshopTheme, MusicGain, true);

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
        m_Air->SetGain(s_IsSilent ? 0.0f : m_AirLevel * AirGain);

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
        m_Air = air == Airs.end() ? nullptr : StartSound(air->second.Loop, 0.0f, true);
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

    void PlaySound(const std::string& name, float gain) {
        std::erase_if(s_Playing, [](const Ref<SoundPlayer>& player) { return !player->IsPlaying(); });
        s_Playing.push_back(StartSound(PickTake(name), gain, false));
    }

    void StopSounds() {
        s_Playing.clear();
    }
}
