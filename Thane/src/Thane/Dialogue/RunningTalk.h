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
#include <Dialogue/TalkPlaceFields.h>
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
        GUID IDIfOther;

        const Dialogue::Part* FindPart(const std::string& name) const;
    };

    struct TalkFrame {
        static const std::vector<DialogueStep> NoSteps;

        static TalkFrame MakeForPart(const TalkDialogue& from, const Dialogue::Part& part);

        TalkFrameKind Kind = TalkFrameKind::Part;
        int Number = 0;

        const std::vector<DialogueStep>* Steps = &NoSteps;
        size_t Next = 0;

        const StepOrAnswer* Effects = nullptr;
        EffectsLeft Left = EffectsLeft::None;

        const TalkDialogue* From = nullptr;
        const Dialogue::Part* Part = nullptr;
    };

    EffectsLeft FindLeft(const StepOrAnswer& effects, EffectsLeft most = EffectsLeft::All);

    enum class TalkStage { New, Running, Stopping, Over };

    enum class TalkWait { Nothing, Line, Answers, Message };

    class RunningTalk : public std::enable_shared_from_this<RunningTalk> {
    public:
        RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options);

        void Update(float appSeconds);
        bool NextLine();
        bool EndWaitOfMessage(int number);
        bool Pick(int number);
        bool Skip();
        void Stop();
        void Forget();

        bool IsRunning() const { return (m_Stage == TalkStage::New || m_Stage == TalkStage::Running) && !IsScriptGone(); }
        bool HasEnded() const { return m_Stage == TalkStage::Over; }
        TalkLine GetLine() const;
        const std::vector<TalkAnswer>& GetAnswers() const { return m_Answers; }
        float GetSecondsLeft() const { return m_SecondsLeft.value_or(0.0f); }
        TalkPlace GetPlace() const;
        const std::map<std::string, std::string>& GetNotes() const { return m_Notes; }

        void NoteOwnerGone(const void* owner);
        void ForgetEntitiesOf(const Scene& scene);

    private:
        bool IsScriptGone() const { return m_Owner.Script && !m_Owner.Script->IsThere(); }

        float TakeSecondsOfOwner(float appSeconds);
        void CountDown(float seconds);
        void StopWaiting();

        std::optional<Variables::Value> FindValue(const std::string& name);
        bool IsTrue(const Conditions& conditions);
        Entity FindSpeaker(const std::string& name) const;
        TextValue ShowValue(const std::string& name, const Variables::Value& value) const;
        Text FillIn(const Text& words);

        MarksByDialogue& GetUsedUp(Once once);
        bool IsUsedUp(const StepOrAnswer& words, const std::string& mark);
        void UseUp(const StepOrAnswer& words, const std::string& mark);

        std::string DescribePath() const;
        int PickListOf(const DialogueStep& step);

        const DialogueStep* PeekNextStep();
        const DialogueStep* FindNextStep();
        void GoInside(const TalkFrame& frame, const std::string& repeated);
        bool RunNextAndTellWait();
        bool Say(const DialogueStep& step);
        bool OfferAnswers(const DialogueStep& step);
        void OfferAnswersAfterLine();
        void WaitForGame(const DialogueStep& step);

        bool RunEffects();
        void ChangeVariables(const StepOrAnswer& effects);
        bool Send(const DialogueMessage& message);

        void GoTo(const DialogueTarget& target, bool comesBack);
        const TalkDialogue& FindOrLoad(const GUID& id);
        const TalkFrame& GetPartFrame() const;

        void BeginAt(const TalkPlace& place);
        void BeginPartAgain(const TalkPlaceLevel& level, const std::optional<TalkFrame>& frame, const std::vector<TalkFrame>& start);
        std::optional<TalkFrame> FindFrame(const TalkPlaceLevel& level);

        void End(bool wasStopped);

        std::string m_Name;
        std::map<GUID, TalkDialogue> m_Dialogues;
        const TalkDialogue* m_OwnDialogue = nullptr;
        std::optional<std::vector<std::string>> m_KnownNames;
        std::map<std::string, std::string> m_Notes;

        TalkOwner m_Owner;
        std::map<std::string, Entity> m_Speakers;
        OwnedFunction<void()> m_OnDone;

        bool m_UsesAppTime = false;
        double m_SecondsPlayed = 0.0;
        std::optional<float> m_SecondsLeft;

        std::vector<TalkFrame> m_Frames;
        std::vector<TalkFrame> m_FramesAtLine;
        TalkPlace m_BeganAt;
        std::string m_RepeatedStep;
        int m_StepsInFrame = 0;

        MarksByDialogue m_UsedUp;
        TalkLine m_Line;

        const DialogueStep* m_AnswersStep = nullptr;
        std::vector<const DialogueAnswer*> m_OfferedAnswers;
        std::vector<TalkAnswer> m_Answers;

        TalkStage m_Stage = TalkStage::New;
        TalkWait m_Wait = TalkWait::Nothing;
        int m_SentCount = 0;
        bool m_IsSkipping = false;
    };
}
