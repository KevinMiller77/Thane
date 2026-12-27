#include "AudioCore.h"

#include "SoundOutput.h"

#include <algorithm>
#include <utility>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_LowestPitch = 0.0001f;
    static constexpr float s_HighestPitch = 100.0f;

    static SoundOutput* s_Output = nullptr;
    static ma_engine* s_Engine = nullptr;

    void Audio::Init() {
        if (s_Output)
            return;

        s_Output = new SoundOutput(ma_context_config_init());
        s_Output->FollowDefaultDevice();
        s_Engine = s_Output->GetEngine();
    }

    void Audio::Shutdown() {
        s_Engine = nullptr;
        delete s_Output;
        s_Output = nullptr;
    }

    bool Audio::IsInitialized() {
        return s_Engine != nullptr;
    }

    void Audio::SetListener(const Vec3f& position, const Vec3f& forward, const Vec3f& up) {
        if (!s_Engine)
            return;

        ma_engine_listener_set_position(s_Engine, 0, position.X, position.Y, position.Z);
        ma_engine_listener_set_direction(s_Engine, 0, forward.X, forward.Y, forward.Z);
        ma_engine_listener_set_world_up(s_Engine, 0, up.X, up.Y, up.Z);
    }

    Ref<SoundPlayer> SoundPlayer::Create(const AssetRef<Sound>& sound, bool spatial, bool loop, float gain, float pitch) {
        Ref<SoundPlayer> player = CreateRef<SoundPlayer>();
        player->m_Sound = sound;
        player->m_Spatial = spatial;
        player->m_Loop = loop;
        player->m_Gain = gain;
        player->m_Pitch = pitch;

        if (!s_Engine || !sound.Get() || sound.Get()->GetEncoded().empty())
            return player;

        const std::vector<uint8_t>& encoded = sound.Get()->GetEncoded();
        ma_decoder* decoder = new ma_decoder();
        ma_result result = ma_decoder_init_memory(encoded.data(), encoded.size(), nullptr, decoder);

        if (result != MA_SUCCESS) {
            LOG_ERR("[Audio] Couldn't decode %s: %s\n", sound.Get()->GetCodeName().c_str(), ma_result_description(result));
            delete decoder;
            return player;
        }

        ma_sound* voice = new ma_sound();
        result = ma_sound_init_from_data_source(s_Engine, decoder, 0, nullptr, voice);

        if (result != MA_SUCCESS) {
            LOG_ERR("[Audio] Couldn't play %s: %s\n", sound.Get()->GetCodeName().c_str(), ma_result_description(result));
            ma_decoder_uninit(decoder);
            delete decoder;
            delete voice;
            return player;
        }

        player->m_Decoder = decoder;
        player->m_Voice = voice;

        ma_sound_set_spatialization_enabled(voice, spatial);
        ma_sound_set_looping(voice, loop);
        ma_sound_set_volume(voice, gain);
        ma_sound_set_pitch(voice, pitch);

        return player;
    }

    SoundPlayer::~SoundPlayer() {
        if (!m_Voice)
            return;

        // After Audio::Shutdown the voice's node graph is gone, so only the memory is freed
        if (s_Engine)
            ma_sound_uninit(m_Voice);
        delete m_Voice;

        ma_decoder_uninit(m_Decoder);
        delete m_Decoder;
    }

    float SoundPlayer::GetLengthSeconds() const {
        float length = 0.0f;

        if (m_Voice)
            ma_sound_get_length_in_seconds(m_Voice, &length);

        return length;
    }

    float SoundPlayer::GetPlayedSeconds() const {
        float played = 0.0f;

        if (m_Voice)
            ma_sound_get_cursor_in_seconds(m_Voice, &played);

        return played;
    }

    void SoundPlayer::SetPosition(const Vec3f& position) {
        if (m_Voice)
            ma_sound_set_position(m_Voice, position.X, position.Y, position.Z);
    }

    void SoundPlayer::SetSpatial(bool spatial) {
        m_Spatial = spatial;

        if (m_Voice)
            ma_sound_set_spatialization_enabled(m_Voice, spatial);
    }

    void SoundPlayer::SetLoop(bool loop) {
        m_Loop = loop;

        if (m_Voice)
            ma_sound_set_looping(m_Voice, loop);
    }

    void SoundPlayer::SetGain(float gain) {
        m_Gain = gain;

        if (m_Voice)
            ma_sound_set_volume(m_Voice, gain);
    }

    void SoundPlayer::SetPitch(float pitch) {
        m_Pitch = pitch;
        MatchPitch();
    }

    void SoundPlayer::SetSpeed(float speed) {
        if (m_Speed == speed)
            return;

        m_Speed = speed;
        MatchPitch();
    }

    // A voice can't have a pitch of 0, so then it stops, and goes on from the same spot
    void SoundPlayer::MatchPitch() {
        if (IsTooSlowToHear()) {
            m_IsFrozen = m_IsFrozen || Interrupt();
            return;
        }

        if (m_Voice)
            ma_sound_set_pitch(m_Voice, std::min(m_Pitch * m_Speed, s_HighestPitch));

        if (std::exchange(m_IsFrozen, false))
            GoOn();
    }

    bool SoundPlayer::IsTooSlowToHear() const {
        return m_Speed < 1.0f && m_Pitch * m_Speed < s_LowestPitch;
    }

    // Says if there is something left to play. A voice at its end still counts as playing for a moment, and would start again
    bool SoundPlayer::Interrupt() {
        if (!m_Voice || !s_Engine || !ma_sound_is_playing(m_Voice))
            return false;

        ma_sound_stop(m_Voice);
        m_WasInterrupted = true;

        return !EndedAfterInterrupt();
    }

    // The voice may still reach its end just after it was told to stop. If the game itself plays it again, that end is forgotten
    bool SoundPlayer::EndedAfterInterrupt() const {
        return m_WasInterrupted && ma_sound_at_end(m_Voice);
    }

    void SoundPlayer::GoOn() {
        if (!EndedAfterInterrupt())
            Start();
    }

    void SoundPlayer::Play() {
        m_WasInterrupted = false;
        m_IsPaused = false;
        m_IsFrozen = IsTooSlowToHear();

        if (!m_IsFrozen)
            Start();
    }

    void SoundPlayer::Start() {
        if (m_Voice && s_Engine)
            ma_sound_start(m_Voice);
    }

    void SoundPlayer::Stop() {
        m_IsPaused = false;
        m_IsFrozen = false;

        if (!m_Voice || !s_Engine)
            return;

        ma_sound_stop(m_Voice);
        ma_sound_seek_to_pcm_frame(m_Voice, 0);
    }

    // A sound that its scene's speed froze isn't over, so it counts too
    bool SoundPlayer::IsPlaying() const {
        return m_Voice && s_Engine && ((m_IsFrozen && !EndedAfterInterrupt()) || ma_sound_is_playing(m_Voice));
    }

    void SoundPlayer::Pause() {
        if (std::exchange(m_IsFrozen, false) || Interrupt())
            m_IsPaused = true;
    }

    // Only a sound that was playing when it was paused goes on
    void SoundPlayer::Resume() {
        if (!std::exchange(m_IsPaused, false))
            return;

        m_IsFrozen = IsTooSlowToHear();
        if (!m_IsFrozen)
            GoOn();
    }
}
