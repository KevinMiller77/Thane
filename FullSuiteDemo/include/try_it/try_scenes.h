#pragma once

#include <vector>

#include <Thane.h>

namespace Demo {
    std::vector<Thane::SceneFunction> ListTryScenes();
    void BuildTalkRoom(Thane::Scene& scene);
    std::vector<Thane::SceneFunction> ListPictureScenes();
    std::vector<Thane::SceneFunction> ListPhysicsScenes();
    std::vector<Thane::SceneFunction> ListSoundScenes();
    std::vector<Thane::SceneFunction> ListSavedScenes();
    void RegisterTryRooms();
}
