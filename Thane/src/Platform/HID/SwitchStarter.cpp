#include "SwitchStarter.h"

#include <chrono>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_RetrySeconds = 1.0f;

    // All at once, because after that each one is waited for
    SwitchStarter::~SwitchStarter() {
        for (auto& [handle, attempt] : m_Attempts)
            *attempt.IsCancelled = true;
    }

    void SwitchStarter::AskGamepad(Attempt& attempt) {
        attempt.Answer = std::async(std::launch::async, [start = attempt.Start, isCancelled = attempt.IsCancelled] { return start(*isCancelled); });
    }

    void SwitchStarter::Begin(const void* handle, const HidDevice& device, const StartFn& start) {
        if (IsStarting(handle))
            return;

        Attempt& attempt = m_Attempts[handle];
        attempt.Device = device;
        attempt.Start = start;
        AskGamepad(attempt);
    }

    // Waits for the question that is being asked, but not for those after it
    void SwitchStarter::Cancel(const void* handle) {
        const auto attempt = m_Attempts.find(handle);
        if (attempt == m_Attempts.end())
            return;

        *attempt->second.IsCancelled = true;
        m_Attempts.erase(attempt);
    }

    bool SwitchStarter::IsStarting(const void* handle) const {
        return m_Attempts.count(handle) > 0;
    }

    // Another program, such as Steam, can keep us from starting it. Then it is read with the usual ranges, and we go on trying
    void SwitchStarter::AddStarted(HidGamepads& gamepads, float passedSeconds) {
        for (auto next = m_Attempts.begin(); next != m_Attempts.end();) {
            auto current = next++;
            auto& [handle, attempt] = *current;

            if (!attempt.Answer.valid()) {
                attempt.SecondsToNextTry -= passedSeconds;
                if (attempt.SecondsToNextTry <= 0.0f)
                    AskGamepad(attempt);
                continue;
            }

            if (attempt.Answer.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                continue;

            std::optional<StickRanges> ranges = attempt.Answer.get();
            if (ranges) {
                attempt.Device.Ranges = *ranges;
                gamepads.Add(handle, attempt.Device);
                m_Attempts.erase(current);
                continue;
            }

            attempt.SecondsToNextTry = s_RetrySeconds;
            if (!gamepads.IsKnown(handle)) {
                LOG_ERR("[Gamepads] Can't start a Switch gamepad. Another program may be using it\n");
                gamepads.Add(handle, attempt.Device);
            }
        }
    }
}
