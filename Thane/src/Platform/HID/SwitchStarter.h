#pragma once

#include <atomic>
#include <functional>
#include <future>
#include <optional>
#include <unordered_map>

#include <Core/Ref.h>

#include "HidGamepads.h"

namespace Thane {
    class SwitchStarter {
    public:
        using StartFn = std::function<std::optional<StickRanges>(const std::atomic<bool>& isCancelled)>;

        SwitchStarter() = default;
        ~SwitchStarter();

        SwitchStarter(const SwitchStarter&) = delete;
        SwitchStarter& operator=(const SwitchStarter&) = delete;

        void Begin(const void* handle, const HidDevice& device, const StartFn& start);
        void Cancel(const void* handle);
        bool IsStarting(const void* handle) const;

        void AddStarted(HidGamepads& gamepads, float passedSeconds);

    private:
        struct Attempt {
            HidDevice Device;
            StartFn Start;

            Ref<std::atomic<bool>> IsCancelled = CreateRef<std::atomic<bool>>(false);
            std::future<std::optional<StickRanges>> Answer;
            float SecondsToNextTry = 0.0f;
        };

        static void AskGamepad(Attempt& attempt);

        std::unordered_map<const void*, Attempt> m_Attempts;
    };
}
