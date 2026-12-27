#pragma once

#include <functional>
#include <string>

#include <Core/Ref.h>

namespace Thane {
    struct ScriptOwner;

    struct TalkOwner {
        const void* Object = nullptr;
        Ref<ScriptOwner> Script;

        std::string SceneName;
        const double* SecondsPlayed = nullptr;

        std::function<void()> OnAnswers;
    };
}
