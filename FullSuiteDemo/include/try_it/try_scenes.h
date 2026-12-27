#pragma once

#include <vector>

#include <Thane.h>

namespace Demo {
    std::vector<Thane::SceneFunction> ListTryScenes();
    void BuildTalkRoom(Thane::Scene& scene);
}
