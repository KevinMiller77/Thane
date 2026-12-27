#pragma once

#include <limits>
#include <optional>

#include <Core/ThaneCommon.h>
#include <Core/ThaneInternal.h>

#include "TimedTask.h"

namespace Thane {
    inline constexpr int Forever = std::numeric_limits<int>::max();

    class ListedTask : public TimedTask {
    public:
        static constexpr float ShortestSeconds = 0.0001f;

        ListedTask(bool usesAppTime, const Ref<ScriptOwner>& owner);

        virtual bool IsTimer() const { return false; }

        virtual void StartFrame() {}
        virtual void AddTime(float seconds) = 0;
        virtual bool IsDue() const = 0;
        virtual double GetPartOfFrame(float frameSeconds) const = 0;
        virtual void RunWhenDue() = 0;

        virtual void EndIfFunctionIsGone() {}
        virtual void LetGoOfFunctions() = 0;

        virtual std::optional<float> GetFrameSeconds(std::optional<float> seconds, float appSeconds) const;

    THANE_INTERNAL:
        bool BelongsTo(const Ref<ScriptOwner>& owner) const { return GetOwner() == owner; }
        bool UsesAppTime() const { return m_UsesAppTime; }
        bool IgnoresSceneSpeed() const;
        bool HasStartedInThisFrame() const;
        bool WaitsForNextFrame() const { return HasStartedInThisFrame() && !m_StartedBeforeUpdates; }

    private:
        bool m_UsesAppTime;
        uint64 m_FrameOfStart;
        bool m_StartedBeforeUpdates;
    };
}
