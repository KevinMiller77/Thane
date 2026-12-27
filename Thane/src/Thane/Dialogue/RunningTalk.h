#pragma once

#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Dialogue/Dialogue.h>
#include <Dialogue/DialogueStep.h>
#include <Dialogue/Talk.h>
#include <Scene/OwnedFunction.h>

namespace Thane {
    struct TalkOwner {
        const void* Object = nullptr;
        Ref<ScriptOwner> Script;

        std::string SceneName;
    };

    struct TalkFrame {
        const std::vector<DialogueStep>* Steps = nullptr;
        const StepOrAnswer* EffectsAfter = nullptr;
        const Dialogue::Part* Part = nullptr;

        size_t Next = 0;
    };

    class RunningTalk : public std::enable_shared_from_this<RunningTalk> {
    public:
        RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options);

        void Update();
        bool NextLine();
        void Stop();
        void Forget();

        bool IsRunning() const { return !m_HasEnded && IsOwnerThere(); }
        bool HasEnded() const { return m_HasEnded; }
        TalkLine GetLine() const;
        const std::map<std::string, std::string>& GetNotes() const { return m_Notes; }

        void NoteOwnerGone(const void* owner);
        void ForgetEntitiesOf(const Scene& scene);

    private:
        bool IsOwnerThere() const;

        std::optional<Variables::Value> FindValue(const std::string& name);
        bool IsTrue(const Conditions& conditions);

        const DialogueStep* FindNextStep();
        void RunNext();
        void Say(const DialogueStep& step);

        void RunEffects(const StepOrAnswer& effects);
        void Send(const DialogueMessage& message);
        const std::string& GetPartName() const;

        void End(bool wasStopped);

        std::string m_Name;
        std::deque<Dialogue::Part> m_Parts;
        std::map<std::string, std::string> m_Notes;

        TalkOwner m_Owner;
        std::map<std::string, Entity> m_Speakers;
        OwnedFunction<void()> m_OnDone;

        std::vector<TalkFrame> m_Frames;
        TalkLine m_Line;

        bool m_HasStarted = false;
        bool m_IsWaiting = false;
        bool m_HasSaid = false;
        bool m_HasEnded = false;
        bool m_IsOwnerGone = false;
    };
}
