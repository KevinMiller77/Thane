#pragma once

#include <string>

#include <Thane.h>

namespace Demo {
    Str( ShowYes   );
    Str( ShowNo    );
    Str( ShowClick );

    enum class Volume { Master, Music, Effects };

    class SoundOnNotify : public Thane::NativeScript {
    protected:
        void OnNotify(const std::string& name) override;
    };

    class RoomSounds {
    public:
        void OnUpdate(float ts);
        void Stop();

    private:
        void EnterRoom(const std::string& room);

        Ref<Thane::SoundPlayer> m_Music;
        Ref<Thane::SoundPlayer> m_Air;

        std::string m_Room;
        float m_AirLevel = 0.0f;
        float m_NextFarSound = 0.0f;
        bool m_WasSwitching = false;
    };

    void RegisterSounds();
    float GetBalancedGain(const std::string& name);
    void SetSilent(bool isSilent);
    bool IsSilent();

    float GetVolume(Volume kind);
    void SetVolume(Volume kind, float volume);
    void LoadVolumes();
    void SaveVolumes();

    void PlaySound(const std::string& name, float gain = 1.0f);
    void StopSounds();
}
