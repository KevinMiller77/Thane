#pragma once

#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Dialogue/Dialogue.h>
#include <Dialogue/DialogueMemory.h>
#include <Dialogue/DialogueStep.h>
#include <Dialogue/Talk.h>
#include <Scene/OwnedFunction.h>

namespace Thane {
    struct TalkOwner {
        const void* Object = nullptr;
        Ref<ScriptOwner> Script;

        std::string SceneName;
        const double* SecondsPlayed = nullptr;
    };

    struct TalkDialogue {
        std::string Name;
        std::deque<Dialogue::Part> Parts;
        bool RemembersLines = false;

        const Dialogue::Part* FindPart(const std::string& name) const;
    };

    enum class EffectsToRun { All, WithoutWay, OnlyWay };

    struct TalkFrame {
        const std::vector<DialogueStep>* Steps = nullptr;
        const StepOrAnswer* EffectsAfter = nullptr;
        EffectsToRun Which = EffectsToRun::All;

        const TalkDialogue* From = nullptr;
        const Dialogue::Part* Part = nullptr;

        size_t Next = 0;
    };

    class RunningTalk : public std::enable_shared_from_this<RunningTalk> {
    public:
        RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options);

        void Update(float appSeconds);
        bool NextLine();
        bool Pick(int number);
        void Stop();
        void Forget();

        bool IsRunning() const { return !m_HasEnded && IsOwnerThere(); }
        bool HasEnded() const { return m_HasEnded; }
        TalkLine GetLine() const;
        const std::vector<TalkAnswer>& GetAnswers() const { return m_Answers; }
        float GetSecondsLeft() const { return m_SecondsLeft.value_or(0.0f); }
        const std::map<std::string, std::string>& GetNotes() const { return m_Notes; }

        void NoteOwnerGone(const void* owner);
        void ForgetEntitiesOf(const Scene& scene);

    private:
        bool IsOwnerThere() const;

        float TakeSecondsOfOwner(float appSeconds);
        void CountDown(float seconds);
        void StopWaiting();

        std::optional<Variables::Value> FindValue(const std::string& name);
        bool IsTrue(const Conditions& conditions);
        TextValue ShowValue(const std::string& name, const Variables::Value& value) const;
        Text FillIn(const Text& words);

        MarksByDialogue& GetUsedUp(Once once);
        bool IsUsedUp(const StepOrAnswer& words, const std::string& mark);
        void UseUp(const StepOrAnswer& words, const std::string& mark);

        const DialogueStep* PeekNextStep();
        const DialogueStep* FindNextStep();
        void RunNext();
        void Say(const DialogueStep& step);
        bool OfferAnswers(const DialogueStep& step);
        void OfferAnswersAfterLine();
        void WaitForGame(const DialogueStep& step);
        void WarnNotYet(const DialogueStep& step) const;
        void WarnNotYet(bool isUsed, const char* word) const;

        void RunEffects(const StepOrAnswer& effects, EffectsToRun which = EffectsToRun::All);
        void ChangeAndSend(const StepOrAnswer& effects);
        void Send(const DialogueMessage& message);

        void GoTo(const DialogueTarget& target, bool comesBack);
        const TalkDialogue& FindOrLoad(const GUID& id);
        const TalkFrame& GetPartFrame() const;

        void End(bool wasStopped);

        std::string m_Name;
        std::map<GUID, TalkDialogue> m_Dialogues;
        std::optional<std::vector<std::string>> m_KnownNames;
        std::map<std::string, std::string> m_Notes;

        TalkOwner m_Owner;
        std::map<std::string, Entity> m_Speakers;
        OwnedFunction<void()> m_OnDone;

        bool m_UsesAppTime = false;
        double m_SecondsPlayed = 0.0;
        std::optional<float> m_SecondsLeft;

        std::vector<TalkFrame> m_Frames;
        MarksByDialogue m_UsedUp;
        TalkLine m_Line;

        const DialogueStep* m_AnswersStep = nullptr;
        std::vector<const DialogueAnswer*> m_OfferedAnswers;
        std::vector<TalkAnswer> m_Answers;

        bool m_HasStarted = false;
        bool m_IsWaiting = false;
        bool m_HasSaid = false;
        bool m_HasEnded = false;
        bool m_IsOwnerGone = false;
    };
}
