#pragma once

#include <vector>

#include <Asset/AssetRef.h>
#include <Audio/AudioCore.h>
#include <Audio/Sound.h>
#include <Core/Ref.h>

namespace Thane {
    class UISounds {
    public:
        static void Play(const AssetRef<Sound>& sound);
        static void PlayForFocus(const AssetRef<Sound>& sound);
        static const std::vector<Ref<SoundPlayer>>& GetPlaying();

        static void MatchVolume();
        static void Stop();
    };
}
