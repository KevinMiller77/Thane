#include "Layer.h"

#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogues.h>
#include <Motion/SequenceTask.h>
#include <Scene/RunningScript.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( AddQuestion );

    void Layer::RunAttach() {
        m_IsOn = true;
        OnAttach();
    }

    void Layer::RunDetach() {
        m_IsOn = false;
        m_WasOn = true;
        m_TimedCalls.StopAll();
        Dialogues::ForgetQuestionsOf(this);
        Dialogues::NoteOwnerGone(this);
        OnDetach();
    }

    void Layer::StartFrame() {
        m_TimedCalls.StartFrame();
    }

    // Another layer can have popped this one in the same frame
    void Layer::RunFixedUpdate(float dt) {
        if (m_IsOn)
            OnFixedUpdate(dt);
    }

    // A timer can pop its own layer, and then there is nothing left to update
    void Layer::RunUpdate(float ts) {
        m_SecondsPlayed += ts;
        m_TimedCalls.Update(ts, ts);
        if (m_IsOn)
            OnUpdate(ts);
    }

    void Layer::RunUpdateInPause(float ts) {
        m_TimedCalls.UpdateInPause(ts);
    }

    void Layer::RunImGuiRender() {
        if (m_IsOn)
            OnImGuiRender();
    }

    void Layer::HearPlatformEvent(Event& event) {
        if (m_IsOn)
            OnPlatformEvent(event);
    }

    bool Layer::IsOnOrReport(const char* call) const {
        if (m_IsOn)
            return true;

        if (m_WasOn)
            LOG_ERR("[App] %s calls %s when it is already popped. It would end at once, so nothing happens\n", name.c_str(), call);
        else
            LOG_ERR("[App] %s calls %s before it is on, such as in its constructor, so nothing happens. Use OnAttach\n", name.c_str(), call);

        return false;
    }

    // The layer's own, also when a script has called it. Ends when the layer is popped. Variables of a scene are those of the active one
    void Layer::RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start) {
        const RunningScript noScript(nullptr);
        if (IsOnOrReport(call))
            start(m_TimedCalls, SequenceOwner { .OfFunctions = ScriptOwners(), .OfTalks = { .Object = this, .SecondsPlayed = &m_SecondsPlayed } });
    }

    // As Dialogues::AddQuestion, but it ends when the layer is popped
    void Layer::AddQuestion(const std::string& name, const std::function<Variables::Value(const Talk& talk)>& question) {
        const RunningScript noScript(nullptr);
        if (IsOnOrReport(Str::AddQuestion))
            Dialogues::AddQuestionOf(this, name, question);
    }
}
