#pragma once

#include <doctest/doctest.h>

#include <string>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

struct Speakers {
    Speakers() { Thane::Audio::Init(); }
    ~Speakers() { Thane::Audio::Shutdown(); }
};

// 8-bit mono at 8000 Hz, four seconds of silence
inline Ref<Thane::Sound> MakeSilence(const TempFolder& folder) {
    std::string samples(32000, '\x80');
    std::string wave = std::string("RIFF\x24\x7d\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x40\x1f\0\0\x40\x1f\0\0\x01\0\x08\0data\0\x7d\0\0", 44) + samples;
    REQUIRE(Thane::SaveFile(folder / "silence.wav", wave));

    Ref<Thane::Sound> sound = CreateRef<Thane::Sound>();
    REQUIRE(sound->Import(folder / "silence.wav"));

    return sound;
}
