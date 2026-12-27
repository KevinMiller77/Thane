#include "UISounds.h"

#include <utility>

#include "UISettings.h"

namespace Thane {
    static std::vector<Ref<SoundPlayer>> s_Playing;
    static Ref<SoundPlayer> s_LastForFocus;

    static void ForgetOver() {
        std::erase_if(s_Playing, [](const Ref<SoundPlayer>& player) { return !player->IsPlaying(); });
    }

    // Kept here and not by the screen, because a click often closes its screen
    void UISounds::Play(const AssetRef<Sound>& sound) {
        ForgetOver();
        if (!sound.Get())
            return;

        s_Playing.push_back(SoundPlayer::Create(sound));
        s_Playing.back()->SetGain(UISettings::GetCurrent().SoundVolume);
        s_Playing.back()->Play();
    }

    // Instead of the last one, or a mouse that crosses a long list would play them all at once
    void UISounds::PlayForFocus(const AssetRef<Sound>& sound) {
        std::erase(s_Playing, std::exchange(s_LastForFocus, nullptr));
        Play(sound);
        if (sound.Get())
            s_LastForFocus = s_Playing.back();
    }

    const std::vector<Ref<SoundPlayer>>& UISounds::GetPlaying() {
        ForgetOver();
        return s_Playing;
    }

    // Also those that are playing, so a player who moves a slider for it hears what it does
    void UISounds::MatchVolume() {
        for (const Ref<SoundPlayer>& player : s_Playing)
            player->SetGain(UISettings::GetCurrent().SoundVolume);
    }

    void UISounds::Stop() {
        s_LastForFocus = nullptr;
        s_Playing.clear();
    }
}
