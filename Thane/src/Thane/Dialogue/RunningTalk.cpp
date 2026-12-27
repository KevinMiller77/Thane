#include "RunningTalk.h"

#include <algorithm>
#include <set>
#include <utility>

#include <Asset/AssetManager.h>
#include <Core/AppStates.h>
#include <Dialogue/Dialogues.h>
#include <Events/Events.h>
#include <Scene/NativeScript.h>
#include <Scene/Scene.h>
#include <Storage/KnownVariables.h>
#include <Storage/Storage.h>
#include <Utils/Logging.h>

#include "DialogueWords.h"
#include "StepMarks.h"

namespace Thane {
    LogStr( WithoutAnyWait, "without a line or an answer" );
    LogStr( WhileSkipping,  "while it was skipped, and didn't come to answers or its end" );

    static constexpr int s_MostSteps = 10000;
    const std::vector<DialogueStep> TalkFrame::NoSteps;

    TalkFrame TalkFrame::MakeForPart(const TalkDialogue& from, const Dialogue::Part& part) {
        return { .Kind = TalkFrameKind::Part, .Steps = &part.Steps.GetAll(), .From = &from, .Part = &part };
    }

    // Set, Add and Send in this order, then JumpTo or Visit, and at last End. The most that can be left is what stands there
    EffectsLeft FindLeft(const StepOrAnswer& effects, EffectsLeft most) {
        if (most >= EffectsLeft::All && (!effects.Set.empty() || !effects.Add.empty()))
            return EffectsLeft::All;
        if (most >= EffectsLeft::Send && effects.Send)
            return EffectsLeft::Send;

        if (most >= EffectsLeft::JumpOrVisit && (effects.JumpTo || effects.Visit))
            return EffectsLeft::JumpOrVisit;

        return most >= EffectsLeft::End && effects.Ends ? EffectsLeft::End : EffectsLeft::None;
    }

    // With its own copy of the parts, because a change of the dialogue counts for the next talk
    RunningTalk::RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options, const OwnedFunction<void()>& onDone)
        : m_Name(dialogue.GetCodeNameOrID()), m_Notes(dialogue.GetNotes()), m_Owner(owner), m_Speakers(options.Speakers), m_OnDone(onDone), m_WhenSkipped(options.WhenSkipped), m_UsesAppTime(options.UsesAppTime) {
        if (m_Owner.SecondsPlayed)
            m_SecondsPlayed = *m_Owner.SecondsPlayed;

        const TalkDialogue& own = m_Dialogues[dialogue.GetID()] = { m_Name, dialogue.CopyPartsForTalk(), dialogue.RemembersLines() };
        m_OwnDialogue = &own;
        if (const Dialogue::Part* start = own.FindPart(Str::Start))
            m_Frames.push_back(TalkFrame::MakeForPart(own, *start));
        if (!options.At.IsEmpty())
            BeginAt(options.At);
    }

    const Dialogue::Part* TalkDialogue::FindPart(const std::string& name) const {
        const auto found = std::find_if(Parts.begin(), Parts.end(), [&](const Dialogue::Part& part) { return part.Name == name; });
        return found != Parts.end() ? &*found : nullptr;
    }

    // Without the speaker's entity if it was removed since the line was said
    TalkLine RunningTalk::GetLine() const {
        TalkLine line = m_Line;
        if (!line.SpeakerEntity.IsValid())
            line.SpeakerEntity = {};

        return line;
    }

    void RunningTalk::NoteOwnerGone(const void* owner) {
        if (m_Owner.Object == owner)
            StopWithNextUpdate();
    }

    // Only noted, because this can be called while the scene is taken apart. DialogueEnded comes with the next update
    void RunningTalk::StopWithNextUpdate() {
        m_OnDone = nullptr;
        if (!HasEnded())
            m_Stage = m_Stage == TalkStage::New ? TalkStage::Over : TalkStage::Stopping;
    }

    void RunningTalk::ForgetEntitiesOf(const Scene& scene) {
        std::erase_if(m_Speakers, [&](const auto& speaker) { return speaker.second.GetScene() == &scene; });
        if (m_Line.SpeakerEntity.GetScene() == &scene)
            m_Line.SpeakerEntity = {};
    }

    // What the owner has played since the last frame, so it is slower or stands still with it. The app has no such count.
    // That of a script is the app's time outside of a pause, and its entity can have a speed of its own
    float RunningTalk::TakeSecondsOfOwner(float appSeconds) {
        if (m_UsesAppTime || !m_Owner.SecondsPlayed)
            return appSeconds;

        const double before = std::exchange(m_SecondsPlayed, *m_Owner.SecondsPlayed);
        const float seconds = (float)(m_SecondsPlayed - before);
        if (!m_Owner.Script || !m_Owner.Script->IsThere())
            return seconds;

        const NativeScript& script = *m_Owner.Script->Script;
        return seconds * script.GetScene()->GetEntitySpeeds().Get(script.GetEntity());
    }

    // At the end of its time it goes on as if no answer was there, because none was picked
    void RunningTalk::CountDown(float seconds) {
        if (!m_SecondsLeft)
            return;

        *m_SecondsLeft -= seconds;
        if (*m_SecondsLeft <= 0.0f)
            StopWaiting();
    }

    void RunningTalk::StopWaiting() {
        if (!m_Answers.empty())
            UseUp(*m_AnswersStep, m_AnswersStep->Name);

        m_Answers.clear();
        m_SecondsLeft.reset();
        m_Wait = TalkWait::Nothing;
    }

    // Until it waits. A NextLine from a listener counts in the next frame.
    // It begins only when no state waits to come on, and after each step that a state was pushed in, it goes on in the next frame. That state may be the one that shows it
    void RunningTalk::Update(float appSeconds) {
        if (IsRunning() && m_Stage == TalkStage::New) {
            if (AppStates::HasWaitingChanges())
                return;

            m_Stage = TalkStage::Running;
            Events::Send(DialogueStarted { Talk(shared_from_this()) });
            if (IsRunning() && AppStates::HasWaitingChanges())
                return;
        }
        if (IsRunning())
            CountDown(TakeSecondsOfOwner(appSeconds));

        m_StepsInFrame = 0;
        bool hasWaited = false;
        while (IsRunning() && m_Wait == TalkWait::Nothing && !hasWaited) {
            if (m_StepsInFrame >= s_MostSteps) {
                LOG_ERR("[Dialogue] %s ran %d steps %s, and is now in the part %s. It goes round in a circle, so the talk ends\n", m_Name.c_str(), m_StepsInFrame, m_IsSkipping ? LogStr::WhileSkipping : LogStr::WithoutAnyWait, GetPartFrame().Part->Name.c_str());
                End(false);
                return;
            }

            hasWaited = RunNextAndTellWait() || AppStates::HasWaitingChanges();
        }

        if (!HasEnded() && !IsRunning())
            End(true);
    }

    std::optional<Variables::Value> RunningTalk::FindValue(const std::string& name) {
        const std::optional<Variables::Value> value = KnownVariables::GetValue(name, m_Owner.SceneName);
        return value ? value : Dialogues::FindAnswer(name, Talk(shared_from_this()));
    }

    // The game's own code answers, and it can stop the talk. What kind it gives can't be checked before
    bool RunningTalk::IsTrue(const Conditions& conditions) {
        const auto findValue = [&](const std::string& name) -> std::optional<Variables::Value> {
            if (!IsRunning())
                return std::nullopt;

            const std::optional<Variables::Value> value = FindValue(name);
            const std::string problem = value && Dialogues::IsQuestion(name) ? conditions.DescribeWrongKind(name, *value) : "";

            static std::set<std::string> s_Reported;
            if (!problem.empty() && s_Reported.insert(problem).second)
                LOG_ERR("[Dialogue] %s asks the game, and the answer doesn't fit: %s\n", m_Name.c_str(), problem.c_str());

            return value;
        };

        return conditions.AreTrue(findValue) && IsRunning();
    }

    // Only numbers and words can be read. Of another kind the player sees the name, as if there was no value
    TextValue RunningTalk::ShowValue(const std::string& name, const Variables::Value& value) const {
        return std::visit([&](const auto& held) {
            using Kind = std::decay_t<decltype(held)>;
            if constexpr (std::is_same_v<Kind, int> || std::is_same_v<Kind, float> || std::is_same_v<Kind, std::string>) {
                return TextValue(held);
            } else {
                static std::set<std::pair<std::string, std::string>> s_Reported;
                if (s_Reported.insert({ m_Name, name }).second)
                    LOG_ERR("[Dialogue] %s: %s is %s, and can't be shown in words\n", m_Name.c_str(), name.c_str(), Variables::DescribeKind(value));

                return TextValue("{" + name + "}");
            }
        }, value);
    }

    // Variables and what the game answers. A question can stop the talk, and then nobody reads the rest
    Text RunningTalk::FillIn(const Text& words) {
        if (!m_KnownNames) {
            m_KnownNames.emplace();
            for (const auto& [name, value] : Dialogues::GetKnownNames().value_or(Conditions::KnownNames()))
                m_KnownNames->push_back(name);
        }

        const auto findValue = [this](const std::string& name) -> std::optional<TextValue> {
            if (!IsRunning())
                return TextValue("");

            const std::optional<Variables::Value> value = FindValue(name);
            return value ? std::optional(ShowValue(name, *value)) : std::nullopt;
        };

        return words.WithValues(findValue, *m_KnownNames);
    }

    MarksByDialogue& RunningTalk::GetUsedUp(Once once) {
        switch (once) {
            case Once::Run:         return Storage::Get(Lifetime::Run).GetPart<DialogueMemory>().UsedUp;
            case Once::Playthrough: return Storage::Get(Lifetime::Playthrough).GetPart<DialogueMemory>().UsedUp;
            case Once::Profile:     return Storage::Get(Lifetime::Profile).GetPart<DialogueMemory>().UsedUp;
            default:                return m_UsedUp;
        }
    }

    bool RunningTalk::IsUsedUp(const StepOrAnswer& words, const std::string& mark) {
        return words.Once && HasMark(GetUsedUp(*words.Once), GetPartFrame().From->Name, mark);
    }

    void RunningTalk::UseUp(const StepOrAnswer& words, const std::string& mark) {
        if (words.Once)
            AddMark(GetUsedUp(*words.Once), GetPartFrame().From->Name, mark);
    }

    // Leaves the lists that are over. Null at the end of the talk, or if effects come first.
    // They come after the steps, but an answer changes and tells something before its own steps
    const DialogueStep* RunningTalk::PeekNextStep() {
        while (!m_Frames.empty()) {
            const TalkFrame& frame = m_Frames.back();
            const bool areEffectsFirst = frame.Kind == TalkFrameKind::Answer && frame.Left > EffectsLeft::JumpOrVisit;
            if (!areEffectsFirst && frame.Next < frame.Steps->size())
                return &(*frame.Steps)[frame.Next];
            if (frame.Left != EffectsLeft::None)
                return nullptr;

            m_Frames.pop_back();
        }

        return nullptr;
    }

    // Where the next step stands, to know one without a name again. Only for a run, because the file can change after it
    std::string RunningTalk::DescribePath() const {
        std::string path;
        for (const TalkFrame& frame : m_Frames) {
            if (frame.Kind == TalkFrameKind::Part)
                path = frame.Part->Name;

            path += " " + std::to_string((int)frame.Kind) + "." + std::to_string(frame.Number) + "." + std::to_string(frame.Next);
        }

        return path;
    }

    // Random only keeps its last one, to not play it twice in a row. The others go on where they were in the playthrough
    int RunningTalk::PickListOf(const DialogueStep& step) {
        DialogueMemory& memory = Storage::Get(step.Pick == PickOrder::Random ? Lifetime::Run : Lifetime::Playthrough).GetPart<DialogueMemory>();
        std::vector<int>& played = memory.PlayedLists[GetPartFrame().From->Name][step.Name.empty() ? DescribePath() : step.Name];

        return PickList(step.Pick, (int)step.OneOf.size(), played);
    }

    // An update of the game can put the line of a kept place into this step. Then it goes on at that line
    void RunningTalk::GoInside(const TalkFrame& frame, const std::string& repeated) {
        m_Frames.push_back(frame);
        const auto found = std::find_if(frame.Steps->begin(), frame.Steps->end(), [&](const DialogueStep& step) { return !repeated.empty() && IsOrHasStep(step, repeated); });
        if (found == frame.Steps->end())
            return;

        m_Frames.back().Next = found - frame.Steps->begin();
        m_RepeatedStep = repeated;
    }

    // One whose If is true, and that isn't used up. A line at a kept place was already said, so it isn't asked again.
    // Goes into Then, Else or one of its lists on its way.
    // A line is used up when it is said, and answers when one is picked or their time is over
    const DialogueStep* RunningTalk::FindNextStep() {
        while (const DialogueStep* step = IsRunning() ? PeekNextStep() : nullptr) {
            m_Frames.back().Next++;
            m_StepsInFrame++;

            const std::string repeated = std::exchange(m_RepeatedStep, "");
            const bool isRepeated = !repeated.empty() && IsLineOrAnswers(*step, repeated);
            if (!isRepeated && IsUsedUp(*step, GetMark(*step)))
                continue;

            const bool isTrue = isRepeated || IsTrue(step->If);
            if (isTrue && !step->Say && step->Answers.empty())
                UseUp(*step, step->Name);
            if (isTrue && !step->OneOf.empty()) {
                const int list = PickListOf(*step);
                GoInside({ .Kind = TalkFrameKind::List, .Number = list, .Steps = &step->OneOf[list], .Effects = step, .Left = FindLeft(*step) }, repeated);
                continue;
            }

            const std::vector<DialogueStep>& inside = isTrue ? step->Then : step->Else;
            if (!inside.empty())
                GoInside({ .Kind = isTrue ? TalkFrameKind::Then : TalkFrameKind::Else, .Steps = &inside, .Effects = step, .Left = isTrue ? FindLeft(*step) : EffectsLeft::None }, repeated);
            else if (isTrue)
                return step;
        }

        return nullptr;
    }

    static TalkFrame MakeEffectsFrame(const DialogueStep& step) {
        return { .Kind = TalkFrameKind::Effects, .Effects = &step, .Left = FindLeft(step) };
    }

    // Notes the place of a line before it is said, because the answers that come with it leave its step.
    // True if it came to a wait, also if a listener has ended that already
    bool RunningTalk::RunNextAndTellWait() {
        m_FramesAtLine.clear();
        m_BeganAt = {};
        const DialogueStep* step = FindNextStep();
        if (!IsRunning())
            return false;
        if (step && (step->Say || !step->Answers.empty()))
            m_FramesAtLine = m_Frames;

        const bool isAtEffects = !step && !m_Frames.empty();
        if (isAtEffects)
            return RunEffects();
        if (step && step->Say)
            return Say(*step);

        if (!step) {
            End(false);
        } else if (step->Answers.empty()) {
            m_Frames.push_back(MakeEffectsFrame(*step));
        } else if (OfferAnswers(*step)) {
            WaitForGame(*step);
            return true;
        }

        return false;
    }

    // Those that come next. They aren't left any more when they begin, because who hears them can stop the talk or wait
    bool RunningTalk::RunEffects() {
        TalkFrame& frame = m_Frames.back();
        const StepOrAnswer& effects = *frame.Effects;
        const EffectsLeft next = std::exchange(frame.Left, FindLeft(effects, (EffectsLeft)((int)frame.Left - 1)));

        if (next == EffectsLeft::Send)
            return Send(*effects.Send);

        if (next == EffectsLeft::All)
            ChangeVariables(effects);
        else if (next == EffectsLeft::End)
            End(false);
        else
            GoTo(effects.JumpTo ? *effects.JumpTo : *effects.Visit, !effects.JumpTo);

        return false;
    }

    // Each one is heard at once, and who hears it can stop the talk. Then the rest doesn't happen
    void RunningTalk::ChangeVariables(const StepOrAnswer& effects) {
        for (const VariableEffect& effect : effects.Set) {
            if (IsRunning())
                KnownVariables::SetValue(effect.Name, m_Owner.SceneName, effect.Value);
        }

        for (const VariableEffect& effect : effects.Add) {
            if (IsRunning())
                KnownVariables::AddToValue(effect.Name, m_Owner.SceneName, effect.Value);
        }
    }

    // It waits before it sends, so whoever hears it can go on at once. If nobody asks for it, nobody would ever go on.
    // A skipped talk waits for it too, because a walk or a save can't be left out
    bool RunningTalk::Send(const DialogueMessage& message) {
        m_Wait = message.Waits ? TalkWait::Message : TalkWait::Nothing;
        const DialogueSent sent(Talk(shared_from_this()), ++m_SentCount, message.Name, message.Values, m_IsSkipping);
        Events::Send(sent);

        if (sent.WasAskedFor())
            return message.Waits;

        m_Wait = TalkWait::Nothing;
        static std::set<std::pair<std::string, std::string>> s_Reported;
        if (s_Reported.insert({ m_Name, message.Name }).second)
            LOG_WRN("[Dialogue] %s sends %s in the part %s, and nobody asks for it with Is(\"%s\")\n", m_Name.c_str(), message.Name.c_str(), GetPartFrame().Part->Name.c_str(), message.Name.c_str());

        return false;
    }

    // The one that runs now is the uppermost
    const TalkFrame& RunningTalk::GetPartFrame() const {
        return *std::find_if(m_Frames.rbegin(), m_Frames.rend(), [](const TalkFrame& frame) { return frame.Part != nullptr; });
    }

    // Without an ID it is the one of the part that runs, which can be another one than at the start
    const TalkDialogue& RunningTalk::FindOrLoad(const GUID& id) {
        if (!id.IsValid())
            return *GetPartFrame().From;
        if (const auto known = m_Dialogues.find(id); known != m_Dialogues.end())
            return known->second;

        const Ref<Dialogue> loaded = AssetManager::Load<Dialogue>(id);
        return m_Dialogues[id] = { loaded->CouldNotBeLoaded() ? id.ToString() : loaded->GetCodeNameOrID(), loaded->CopyPartsForTalk(), loaded->RemembersLines(), id };
    }

    // JumpTo leaves the part that runs, but not the one that visits it
    void RunningTalk::GoTo(const DialogueTarget& target, bool comesBack) {
        const TalkDialogue& dialogue = FindOrLoad(target.Dialogue);
        const Dialogue::Part* part = dialogue.FindPart(target.Part);
        if (!part) {
            LOG_ERR("[Dialogue] %s has no part %s, so the talk ends in the part %s\n", dialogue.Name.c_str(), target.Part.c_str(), GetPartFrame().Part->Name.c_str());
            End(false);
            return;
        }

        if (!comesBack) {
            while (!m_Frames.back().Part)
                m_Frames.pop_back();

            m_Frames.pop_back();
        }

        m_Frames.push_back(TalkFrame::MakeForPart(dialogue, *part));
    }

    Entity RunningTalk::FindSpeaker(const std::string& name) const {
        const auto speaker = m_Speakers.find(name);
        return speaker != m_Speakers.end() && speaker->second.IsValid() ? speaker->second : Entity();
    }

    bool RunningTalk::Say(const DialogueStep& step) {
        m_Line = { FillIn(*step.Say), step.By, FindSpeaker(step.By), step.Notes };
        if (!IsRunning())
            return false;

        const TalkDialogue& dialogue = *GetPartFrame().From;
        const std::string& mark = GetMark(step);
        UseUp(step, mark);
        m_Line.WasSeen = HasMark(Storage::Get(Lifetime::Playthrough).GetPart<DialogueMemory>().SaidLines, dialogue.Name, mark);
        if (FindLeft(step) != EffectsLeft::None)
            m_Frames.push_back(MakeEffectsFrame(step));
        else
            OfferAnswersAfterLine();

        const bool isShown = !m_IsSkipping || !m_Answers.empty();
        if (!IsRunning() || !isShown)
            return false;

        if (dialogue.RemembersLines)
            AddMark(Storage::Get(Lifetime::Playthrough).GetPart<DialogueMemory>().SaidLines, dialogue.Name, mark);

        WaitForGame(step);
        return true;
    }

    // If there are answers, their time counts and not that of the line, because they are what is waited for
    void RunningTalk::WaitForGame(const DialogueStep& step) {
        static std::set<std::string> s_Reported;
        if (!Events::IsHeard<DialogueSaid>() && s_Reported.insert(m_Name).second)
            LOG_WRN("[Dialogue] %s waits at a line, but nothing hears DialogueSaid, so nobody sees it or goes on\n", m_Name.c_str());

        m_SecondsLeft = m_Answers.empty() ? step.Seconds : m_AnswersStep->Seconds;
        m_Wait = m_Answers.empty() ? TalkWait::Line : TalkWait::Answers;
        m_IsSkipping = false;
        if (m_Wait == TalkWait::Answers && m_Owner.OnAnswers)
            m_Owner.OnAnswers();

        Events::Send(DialogueSaid { Talk(shared_from_this()), GetLine(), m_Answers });
    }

    // False if none can be picked. Then it goes on as if the step wasn't there, or a list of questions would never end
    bool RunningTalk::OfferAnswers(const DialogueStep& step) {
        m_AnswersStep = &step;
        m_OfferedAnswers.clear();
        m_Answers.clear();
        for (const DialogueAnswer& answer : step.Answers) {
            if (!IsRunning())
                break;

            const std::string& mark = GetMark(answer);
            if (IsUsedUp(answer, mark))
                continue;

            const bool canBePicked = IsTrue(answer.If);
            if (!canBePicked && !answer.Reason)
                continue;

            const bool wasPicked = HasMark(Storage::Get(Lifetime::Playthrough).GetPart<DialogueMemory>().PickedAnswers, GetPartFrame().From->Name, mark);
            m_OfferedAnswers.push_back(&answer);
            m_Answers.push_back({ FillIn(answer.Say), canBePicked, canBePicked ? Text() : FillIn(*answer.Reason), answer.Notes, wasPicked });
        }

        const bool canPickOne = IsRunning() && std::any_of(m_Answers.begin(), m_Answers.end(), [](const TalkAnswer& answer) { return answer.CanBePicked; });
        if (!canPickOne)
            m_Answers.clear();

        return canPickOne;
    }

    // Those right after a line come together with it. No other step is looked at, because its If may only be asked when it is its turn
    void RunningTalk::OfferAnswersAfterLine() {
        while (const DialogueStep* next = IsRunning() ? PeekNextStep() : nullptr) {
            if (next->Answers.empty())
                return;

            m_Frames.back().Next++;
            if (IsUsedUp(*next, next->Name) || !IsTrue(next->If))
                continue;

            if (OfferAnswers(*next))
                return;
        }
    }

    // While answers wait it does nothing, so one button can go on and pick
    bool RunningTalk::NextLine() {
        if (!IsRunning() || m_Wait != TalkWait::Line)
            return false;

        StopWaiting();
        return true;
    }

    // The message that was sent last is the only one that can still wait
    bool RunningTalk::EndWaitOfMessage(int number) {
        if (!IsRunning() || m_Wait != TalkWait::Message || number != m_SentCount)
            return false;

        StopWaiting();
        return true;
    }

    // Also before the first line. While answers wait it does nothing, because nobody chooses for the player.
    // While a message waits it goes on once that wait is over. With Stop it ends wherever it is
    bool RunningTalk::Skip() {
        if (IsRunning() && m_WhenSkipped == TalkSkip::Stop) {
            End(true);
            return true;
        }

        if (!IsRunning() || m_Wait == TalkWait::Answers)
            return false;

        if (m_Wait == TalkWait::Line)
            StopWaiting();

        m_IsSkipping = true;

        return true;
    }

    // The last one that is added runs first, so what stands beside the answers comes after the picked one
    bool RunningTalk::Pick(int number) {
        if (!IsRunning() || m_Wait == TalkWait::Nothing)
            return false;

        const bool isThere = number >= 0 && number < (int)m_Answers.size();
        if (!isThere || !m_Answers[number].CanBePicked) {
            LOG_ERR("[Dialogue] %s: the answer %d %s\n", m_Name.c_str(), number, isThere ? "can't be picked, because its If is false" : "isn't there. They are counted from 0");
            return false;
        }

        const DialogueAnswer& answer = *m_OfferedAnswers[number];
        const std::string& mark = GetMark(answer);
        UseUp(answer, mark);
        AddMark(Storage::Get(Lifetime::Playthrough).GetPart<DialogueMemory>().PickedAnswers, GetPartFrame().From->Name, mark);

        m_FramesAtLine.clear();
        m_Frames.push_back(MakeEffectsFrame(*m_AnswersStep));
        m_Frames.push_back({ .Kind = TalkFrameKind::Answer, .Number = (int)(&answer - m_AnswersStep->Answers.data()), .Steps = &answer.Then, .Effects = &answer, .Left = FindLeft(answer) });

        StopWaiting();
        return true;
    }

    void RunningTalk::Stop() {
        if (IsRunning())
            End(true);
    }

    // When the game closes. Nobody hears of it any more
    void RunningTalk::Forget() {
        m_Stage = TalkStage::Over;
        m_OnDone = nullptr;
    }

    // The function can hold what holds this talk, so it is let go. Who hears the end can remove the owner
    void RunningTalk::End(bool wasStopped) {
        const bool hasStarted = std::exchange(m_Stage, TalkStage::Over) != TalkStage::New;
        if (hasStarted)
            Events::Send(DialogueEnded { Talk(shared_from_this()), wasStopped });

        const OwnedFunction<void()> onDone = std::exchange(m_OnDone, nullptr);
        if (!wasStopped && !IsScriptGone())
            onDone();
    }
}
