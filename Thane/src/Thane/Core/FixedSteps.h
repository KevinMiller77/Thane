#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>

#include <Actions/ActionEvent.h>
#include <Core/ThaneCommon.h>

namespace Thane {
    class FixedSteps {
    public:
        void AddFrame(float ts, float step, uint32 maxSteps);
        void AddPausedFrame();
        bool RunNext(const std::function<void(float dt)>& run);

        bool IsCounting() const { return m_Step > 0.0f; }
        float GetAlpha() const;

    private:
        void HearFrame(const HeardMoments& heard);

        float m_Step = 0.0f;
        float m_Time = 0.0f;

        HeardMoments m_Heard;
        std::set<std::string> m_GoingOn;
        std::map<std::string, ActionMoment> m_EndsInPause;
    };
}
