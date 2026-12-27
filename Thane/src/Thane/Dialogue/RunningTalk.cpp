#include "RunningTalk.h"

#include <algorithm>
#include <set>
#include <utility>

#include <Dialogue/Dialogues.h>
#include <Events/Events.h>
#include <Storage/KnownVariables.h>
#include <Utils/Logging.h>

#include "DialogueWords.h"

namespace Thane {
    static const std::vector<DialogueStep> s_NoSteps;

    // With its own copy of the parts, because a change of the dialogue counts for the next talk
    RunningTalk::RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options)
        : m_Name(dialogue.GetCodeNameOrID()), m_Parts(dialogue.GetParts()), m_Notes(dialogue.GetNotes()), m_Owner(owner), m_Speakers(options.Speakers), m_OnDone(options.OnDone) {
        const auto start = std::find_if(m_Parts.begin(), m_Parts.end(), [](const Dialogue::Part& part) { return part.Name == Str::Start; });
        if (start != m_Parts.end())
            m_Frames.push_back({ .Steps = &start->Steps.GetAll(), .Part = &*start });
    }

    bool RunningTalk::IsOwnerThere() const {
        const bool isScriptGone = m_Owner.Script && !m_Owner.Script->IsThere();
        return !m_IsOwnerGone && !isScriptGone;
    }

    // Without the speaker's entity if it was removed since the line was said
    TalkLine RunningTalk::GetLine() const {
        TalkLine line = m_Line;
        if (!line.SpeakerEntity.IsValid())
            line.SpeakerEntity = {};

        return line;
    }

    // Only noted, because this can be called while the scene is taken apart. DialogueEnded comes with the next update
    void RunningTalk::NoteOwnerGone(const void* owner) {
        if (m_Owner.Object == owner)
            m_IsOwnerGone = true;
    }

    void RunningTalk::ForgetEntitiesOf(const Scene& scene) {
        std::erase_if(m_Speakers, [&](const auto& speaker) { return speaker.second.GetScene() == &scene; });
        if (m_Line.SpeakerEntity.GetScene() == &scene)
            m_Line.SpeakerEntity = {};
    }

    // Until it waits. A NextLine from a listener counts in the next frame
    void RunningTalk::Update() {
        if (IsRunning() && !m_HasStarted) {
            m_HasStarted = true;
            Events::Send(DialogueStarted { Talk(shared_from_this()) });
        }

        m_HasSaid = false;
        while (IsRunning() && !m_IsWaiting && !m_HasSaid)
            RunNext();

        if (!m_HasEnded && !IsRunning())
            End(true);
    }

    std::optional<Variables::Value> RunningTalk::FindValue(const std::string& name) {
        const std::optional<Variables::Value> value = KnownVariables::GetValue(name, m_Owner.SceneName);
        return value ? value : Dialogues::FindAnswer(name, Talk(shared_from_this()));
    }

    // The game's own code answers, and it can stop the talk. What kind it gives can't be checked before
    bool RunningTalk::IsTrue(const Conditions& conditions) {
        const auto findValue = [&](const std::string& name) {
            const std::optional<Variables::Value> value = FindValue(name);
            const std::string problem = value && Dialogues::IsQuestion(name) ? conditions.DescribeWrongKind(name, *value) : "";

            static std::set<std::string> s_Reported;
            if (!problem.empty() && s_Reported.insert(problem).second)
                LOG_ERR("[Dialogue] %s asks the game, and the answer doesn't fit: %s\n", m_Name.c_str(), problem.c_str());

            return value;
        };

        return conditions.AreTrue(findValue) && IsRunning();
    }

    static bool HasEffects(const StepOrAnswer& words) {
        return !words.Set.empty() || !words.Add.empty() || words.Send;
    }

    // Goes into Then or Else on its way. Null at the end of the talk, or if effects come first
    const DialogueStep* RunningTalk::FindNextStep() {
        while (IsRunning() && !m_Frames.empty()) {
            TalkFrame& frame = m_Frames.back();
            if (frame.Next == frame.Steps->size()) {
                if (frame.EffectsAfter)
                    return nullptr;

                m_Frames.pop_back();
                continue;
            }

            const DialogueStep& step = (*frame.Steps)[frame.Next++];
            const bool isTrue = IsTrue(step.If);
            const std::vector<DialogueStep>& inside = isTrue ? step.Then : step.Else;
            if (!inside.empty())
                m_Frames.push_back({ .Steps = &inside, .EffectsAfter = isTrue && HasEffects(step) ? &step : nullptr });
            else if (isTrue)
                return &step;
        }

        return nullptr;
    }

    void RunningTalk::RunNext() {
        const DialogueStep* step = FindNextStep();
        if (!IsRunning())
            return;

        const bool isAtEffects = !step && !m_Frames.empty();
        if (isAtEffects) {
            const StepOrAnswer& effects = *m_Frames.back().EffectsAfter;
            m_Frames.pop_back();
            RunEffects(effects);
        } else if (!step || step->Ends) {
            End(false);
        } else if (step->Say) {
            Say(*step);
        } else {
            RunEffects(*step);
        }
    }

    // Each one is heard at once, and who hears it can stop the talk. Then the rest doesn't happen
    void RunningTalk::RunEffects(const StepOrAnswer& effects) {
        for (const VariableEffect& effect : effects.Set) {
            if (IsRunning())
                KnownVariables::SetValue(effect.Name, m_Owner.SceneName, effect.Value);
        }

        for (const VariableEffect& effect : effects.Add) {
            if (IsRunning())
                KnownVariables::AddToValue(effect.Name, m_Owner.SceneName, effect.Value);
        }

        if (effects.Send && IsRunning())
            Send(*effects.Send);
    }

    void RunningTalk::Send(const DialogueMessage& message) {
        const DialogueSent sent(Talk(shared_from_this()), message.Name, message.Values);
        Events::Send(sent);

        static std::set<std::pair<std::string, std::string>> s_Reported;
        if (!sent.WasAskedFor() && s_Reported.insert({ m_Name, message.Name }).second)
            LOG_WRN("[Dialogue] %s sends %s in the part %s, and nobody asks for it with Is(\"%s\")\n", m_Name.c_str(), message.Name.c_str(), GetPartName().c_str(), message.Name.c_str());
    }

    const std::string& RunningTalk::GetPartName() const {
        const auto frame = std::find_if(m_Frames.rbegin(), m_Frames.rend(), [](const TalkFrame& other) { return other.Part != nullptr; });
        return frame->Part->Name;
    }

    void RunningTalk::Say(const DialogueStep& step) {
        const auto speaker = m_Speakers.find(step.By);
        const bool hasEntity = speaker != m_Speakers.end() && speaker->second.IsValid();

        m_Line = { *step.Say, step.By, hasEntity ? speaker->second : Entity(), step.Notes };
        if (HasEffects(step))
            m_Frames.push_back({ .Steps = &s_NoSteps, .EffectsAfter = &step });

        m_IsWaiting = true;
        m_HasSaid = true;
        Events::Send(DialogueSaid { Talk(shared_from_this()), m_Line });
    }

    bool RunningTalk::NextLine() {
        return IsRunning() && std::exchange(m_IsWaiting, false);
    }

    void RunningTalk::Stop() {
        if (IsRunning())
            End(true);
    }

    // When the game closes. Nobody hears of it any more
    void RunningTalk::Forget() {
        m_HasEnded = true;
        m_OnDone = nullptr;
    }

    // The function can hold what holds this talk, so it is let go. Who hears the end can remove the owner
    void RunningTalk::End(bool wasStopped) {
        m_HasEnded = true;
        const OwnedFunction<void()> onDone = std::exchange(m_OnDone, nullptr);

        if (m_HasStarted)
            Events::Send(DialogueEnded { Talk(shared_from_this()), wasStopped });
        if (!wasStopped && IsOwnerThere())
            onDone();
    }
}
