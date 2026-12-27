#include "FixedSteps.h"

#include <cmath>

#include <Actions/Actions.h>

namespace Thane {
    static bool IsEnd(ActionMoment moment) {
        return moment == ActionMoment::Stopped || moment == ActionMoment::Canceled;
    }

    // The next step sees what was pressed in this frame, however long it takes until then. Steps past maxSteps are dropped, but not a rest shorter than one
    void FixedSteps::AddFrame(float ts, float step, uint32 maxSteps) {
        const float mostTime = step * maxSteps;
        m_Step = step;
        m_Time += ts;

        if (IsCounting() && m_Time >= mostTime + step)
            m_Time = mostTime + std::fmod(m_Time, step);

        const HeardMoments& heard = Actions::GetFrameMoments();
        HearFrame(heard);

        for (const auto& [name, moment] : heard) {
            if (moment != ActionMoment::Started && !IsEnd(moment))
                continue;

            if (Actions::IsHeld(name))
                m_GoingOn.insert(name);
            else
                m_GoingOn.erase(name);
        }
    }

    // The first end counts. Later ones can belong to a menu that has an action with the same name
    void FixedSteps::AddPausedFrame() {
        for (const auto& [name, moment] : Actions::GetFrameMoments()) {
            if (IsEnd(moment) && m_GoingOn.contains(name))
                m_EndsInPause.insert({ name, moment });
        }
    }

    // What ended in a pause and is held again goes on. An end without a start belongs to a menu or to the scene before
    void FixedSteps::HearFrame(const HeardMoments& heard) {
        for (const auto& [name, end] : m_EndsInPause) {
            if (Actions::IsHeld(name))
                continue;

            m_Heard.insert({ name, end });
            m_GoingOn.erase(name);
        }

        for (const auto& [name, moment] : heard) {
            const bool wasGoingOn = m_GoingOn.contains(name) && !m_EndsInPause.contains(name);
            const bool wasTapped = heard.contains({ name, ActionMoment::Started }) && !Actions::IsHeld(name);
            if (!IsEnd(moment) || wasGoingOn || wasTapped)
                m_Heard.insert({ name, moment });
        }

        m_EndsInPause.clear();
    }

    // False if there isn't enough time for one more
    bool FixedSteps::RunNext(const std::function<void(float dt)>& run) {
        if (!IsCounting() || m_Time < m_Step)
            return false;

        Actions::BeginStep(m_Heard);
        run(m_Step);
        Actions::EndStep();

        m_Heard.clear();
        m_Time -= m_Step;

        return true;
    }

    // How far it is from the last step to the next. Before the first frame it is at the last one
    float FixedSteps::GetAlpha() const {
        return IsCounting() ? m_Time / m_Step : 1.0f;
    }
}
