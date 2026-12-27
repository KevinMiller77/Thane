#pragma once

#include <Motion/Ease.h>

#include "Look.h"

namespace Thane {
    class LookMotion {
    public:
        LookMotion(const LookPart& from, double startedAt, float seconds, const Ease& ease)
            : m_From(from), m_StartedAt(startedAt), m_Seconds(seconds), m_Ease(ease) {}

        void SetGoal(const LookPart& goal) { m_Goal = goal; }
        const LookPart& GetGoal() const { return m_Goal; }

        bool IsOver(double now) const { return now >= m_StartedAt + m_Seconds; }
        LookPart GetShown(double now) const;

    private:
        LookPart m_From;
        LookPart m_Goal;

        double m_StartedAt;
        float m_Seconds;
        Ease m_Ease;
    };
}
