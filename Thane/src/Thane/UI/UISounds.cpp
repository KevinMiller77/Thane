#include "UISounds.h"

#include <utility>

#include <Audio/AudioCore.h>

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
        s_Playing.back()->Play();
    }

    // Instead of the last one, or a mouse that crosses a long list would play them all at once
    void UISounds::PlayForFocus(const AssetRef<Sound>& sound) {
        std::erase(s_Playing, std::exchange(s_LastForFocus, nullptr));
        Play(sound);
        if (sound.Get())
            s_LastForFocus = s_Playing.back();
    }

    std::vector<Ref<Sound>> UISounds::GetPlaying() {
        ForgetOver();
        std::vector<Ref<Sound>> sounds;
        for (const Ref<SoundPlayer>& player : s_Playing)
            sounds.push_back(player->GetSound().Get());

        return sounds;
    }

    void UISounds::Stop() {
        s_LastForFocus = nullptr;
        s_Playing.clear();
    }
}
