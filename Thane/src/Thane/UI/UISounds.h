#pragma once

#include <vector>

#include <Asset/AssetRef.h>
#include <Audio/Sound.h>
#include <Core/Ref.h>

namespace Thane {
    class UISounds {
    public:
        static void Play(const AssetRef<Sound>& sound);
        static void PlayForFocus(const AssetRef<Sound>& sound);
        static std::vector<Ref<Sound>> GetPlaying();

        static void Stop();
    };
}
