#include "RunningTalk.h"

#include <algorithm>
#include <set>
#include <utility>

#include <Asset/AssetManager.h>
#include <Dialogue/Dialogues.h>
#include <Events/Events.h>
#include <Storage/KnownVariables.h>
#include <Storage/Storage.h>
#include <Utils/Logging.h>

#include "DialogueWords.h"

namespace Thane {
    LogStr( Colon,          ": " );
    LogStr( WithoutAnyWait, "without a line or an answer" );
    LogStr( WhileSkipping,  "while it was skipped, and didn't come to answers or its end" );

    static constexpr int s_MostSteps = 10000;
    static const std::vector<DialogueStep> s_NoSteps;

    static TalkFrame MakePartFrame(const TalkDialogue& from, const Dialogue::Part& part) {
        return { .Kind = TalkFrameKind::Part, .Steps = &part.Steps.GetAll(), .From = &from, .Part = &part };
    }

    // With its own copy of the parts, because a change of the dialogue counts for the next talk
    RunningTalk::RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options)
        : m_Name(dialogue.GetCodeNameOrID()), m_Notes(dialogue.GetNotes()), m_Owner(owner), m_Speakers(options.Speakers), m_OnDone(options.OnDone), m_UsesAppTime(options.UsesAppTime) {
        if (m_Owner.SecondsPlayed)
            m_SecondsPlayed = *m_Owner.SecondsPlayed;

        const TalkDialogue& own = m_Dialogues[dialogue.GetID()] = { m_Name, dialogue.CopyPartsForTalk(), dialogue.RemembersLines() };
        m_OwnDialogue = &own;
        if (const Dialogue::Part* start = own.FindPart(Str::Start))
            m_Frames.push_back(MakePartFrame(own, *start));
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

    // Only noted, because this can be called while the scene is taken apart. DialogueEnded comes with the next update
    void RunningTalk::NoteOwnerGone(const void* owner) {
        if (m_Owner.Object != owner)
            return;

        m_OnDone = nullptr;
        if (!HasEnded())
            m_Stage = m_Stage == TalkStage::New ? TalkStage::Over : TalkStage::Stopping;
    }

    void RunningTalk::ForgetEntitiesOf(const Scene& scene) {
        std::erase_if(m_Speakers, [&](const auto& speaker) { return speaker.second.GetScene() == &scene; });
        if (m_Line.SpeakerEntity.GetScene() == &scene)
            m_Line.SpeakerEntity = {};
    }

    // What the owner has played since the last frame, so it is slower or stands still with it. The app has no such count
    float RunningTalk::TakeSecondsOfOwner(float appSeconds) {
        if (m_UsesAppTime || !m_Owner.SecondsPlayed)
            return appSeconds;

        const double before = std::exchange(m_SecondsPlayed, *m_Owner.SecondsPlayed);
        return (float)(m_SecondsPlayed - before);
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

    // Until it waits. A NextLine from a listener counts in the next frame
    void RunningTalk::Update(float appSeconds) {
        if (IsRunning() && m_Stage == TalkStage::New) {
            m_Stage = TalkStage::Running;
            Events::Send(DialogueStarted { Talk(shared_from_this()) });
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

            hasWaited = RunNextAndTellWait();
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

    // What a line or an answer is remembered by. A step that is added above it doesn't change that
    static const std::string& GetMark(const DialogueAnswer& answer) {
        return answer.Name.empty() ? answer.Say.GetIDOrWords() : answer.Name;
    }

    static const std::string& GetMark(const DialogueStep& step) {
        return step.Name.empty() && step.Say ? step.Say->GetIDOrWords() : step.Name;
    }

    static std::string DescribeWord(const char* word, const std::string& behind) {
        return word + (LogStr::Colon + behind);
    }

    static std::vector<const std::vector<DialogueStep>*> GetListsInside(const DialogueStep& step) {
        std::vector<const std::vector<DialogueStep>*> lists = { &step.Then, &step.Else };
        for (const std::vector<DialogueStep>& list : step.OneOf)
            lists.push_back(&list);
        for (const DialogueAnswer& answer : step.Answers)
            lists.push_back(&answer.Then);

        return lists;
    }

    // What a step is known by in a kept place: its name, its words, or what it does. A number would be wrong when a step is added above it
    static std::string DescribeStep(const DialogueStep& step) {
        if (const std::string& mark = GetMark(step); !mark.empty())
            return mark;
        if (!step.Answers.empty())
            return GetMark(step.Answers[0]);

        for (const std::vector<DialogueStep>* list : GetListsInside(step)) {
            if (!list->empty())
                return DescribeStep(list->front());
        }

        if (step.Send)
            return DescribeWord(Str::Send, step.Send->Name);
        if (step.JumpTo || step.Visit)
            return DescribeWord(Str::JumpTo, step.JumpTo ? step.JumpTo->Part : step.Visit->Part);
        if (!step.Set.empty() || !step.Add.empty())
            return DescribeWord(Str::Set, (step.Set.empty() ? step.Add : step.Set)[0].Name);

        return Str::End;
    }

    static bool IsStep(const DialogueStep& step, const std::string& description) {
        return DescribeStep(step) == description || std::any_of(step.Answers.begin(), step.Answers.end(), [&](const DialogueAnswer& answer) { return GetMark(answer) == description; });
    }

    static bool IsLineOrAnswers(const DialogueStep& step, const std::string& description) {
        return (step.Say || !step.Answers.empty()) && IsStep(step, description);
    }

    static bool HasStep(const std::vector<DialogueStep>& steps, const std::string& description);

    // It is the step, or it has it inside. So a step around a line is found by that line, whatever else is added to it
    static bool IsOrHasStep(const DialogueStep& step, const std::string& description) {
        const std::vector<const std::vector<DialogueStep>*> lists = GetListsInside(step);
        return IsStep(step, description) || std::any_of(lists.begin(), lists.end(), [&](const std::vector<DialogueStep>* list) { return HasStep(*list, description); });
    }

    static bool HasStep(const std::vector<DialogueStep>& steps, const std::string& description) {
        return std::any_of(steps.begin(), steps.end(), [&](const DialogueStep& step) { return IsOrHasStep(step, description); });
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

    // Set, Add and Send in this order, and then JumpTo or Visit. The most that can be left is what stands there
    static EffectsLeft FindLeft(const StepOrAnswer& effects, EffectsLeft most = EffectsLeft::All) {
        if (most >= EffectsLeft::All && (!effects.Set.empty() || !effects.Add.empty()))
            return EffectsLeft::All;
        if (most >= EffectsLeft::Send && effects.Send)
            return EffectsLeft::Send;

        return most >= EffectsLeft::JumpOrVisit && (effects.JumpTo || effects.Visit) ? EffectsLeft::JumpOrVisit : EffectsLeft::None;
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
        return { .Kind = TalkFrameKind::Effects, .Steps = &s_NoSteps, .Effects = &step, .Left = FindLeft(step) };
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

        if (!step || step->Ends) {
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

        m_Frames.push_back(MakePartFrame(dialogue, *part));
    }

    bool RunningTalk::Say(const DialogueStep& step) {
        const auto speaker = m_Speakers.find(step.By);
        const bool hasEntity = speaker != m_Speakers.end() && speaker->second.IsValid();

        m_Line = { FillIn(*step.Say), step.By, hasEntity ? speaker->second : Entity(), step.Notes };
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
    // While a message waits it goes on once that wait is over
    bool RunningTalk::Skip() {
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

    // Where it began, until its first step. Waiting at a line, that line comes again, and a message that still waits is sent again. Otherwise it goes on after what has just happened.
    // From the innermost level out, because all around it are known by it
    TalkPlace RunningTalk::GetPlace() const {
        if (!m_BeganAt.IsEmpty())
            return m_BeganAt;

        TalkPlaceFields place { m_Name, {}, m_UsedUp };
        const std::vector<TalkFrame>& frames = m_FramesAtLine.empty() ? m_Frames : m_FramesAtLine;
        std::string inside;
        for (auto it = frames.rbegin(); it != frames.rend(); ++it) {
            const TalkFrame& frame = *it;
            TalkPlaceLevel level { .Kind = frame.Kind, .Number = frame.Number, .Left = frame.Left };
            if (frame.Kind == TalkFrameKind::Part) {
                level.Part = frame.Part->Name;
                if (frame.From->IDIfOther.IsValid())
                    level.OtherDialogue = frame.From->IDIfOther.ToString();
            } else if (frame.Kind == TalkFrameKind::Answer) {
                const DialogueAnswer* answer = static_cast<const DialogueAnswer*>(frame.Effects);
                level.Answer = GetMark(*answer);
                level.Number = (int)std::count_if(answer - frame.Number, answer, [&](const DialogueAnswer& other) { return GetMark(other) == level.Answer; });
            }

            if (frame.Next > 0) {
                const auto step = frame.Steps->begin() + (frame.Next - 1);
                level.Step = inside.empty() ? DescribeStep(*step) : inside;
                level.SameBefore = (int)std::count_if(frame.Steps->begin(), step, [&](const DialogueStep& other) { return IsOrHasStep(other, level.Step); });
            }

            if (frame.Kind == TalkFrameKind::Part)
                inside.clear();
            else if (inside.empty())
                inside = level.Step.empty() ? level.Answer : level.Step;

            place.Levels.insert(place.Levels.begin(), level);
        }

        if (!m_FramesAtLine.empty())
            place.Levels.back().IsAgain = true;
        else if (m_Wait == TalkWait::Message)
            place.Levels.back().Left = EffectsLeft::Send;

        return TalkPlace(place);
    }

    // How many steps are done before it goes on there. Nothing if the step is gone
    static std::optional<size_t> FindNextNumber(const std::vector<DialogueStep>& steps, const TalkPlaceLevel& level) {
        if (level.Step.empty())
            return 0;

        std::optional<size_t> found;
        int left = level.SameBefore;
        for (size_t i = 0; i < steps.size() && left >= 0; i++) {
            if (IsOrHasStep(steps[i], level.Step)) {
                found = level.IsAgain ? i : i + 1;
                left--;
            }
        }

        return found;
    }

    // Of those that are the same it is the one with that number, if it has the step. Else the first that has it, because the file can have changed
    template<typename T, typename IsSame, typename HasStep>
    static std::optional<int> FindSame(const std::vector<T>& all, int number, const IsSame& isSame, const HasStep& hasStep) {
        std::optional<int> first;
        int sameBefore = 0;
        for (int i = 0; i < (int)all.size(); i++) {
            if (!isSame(all[i]))
                continue;

            const bool isRightNumber = sameBefore++ == number;
            if (!hasStep(all[i]))
                continue;
            if (isRightNumber)
                return i;
            if (!first)
                first = i;
        }

        return first;
    }

    // Inside the step where the level below it is. Nothing if the file has changed, and it is gone
    std::optional<TalkFrame> RunningTalk::FindFrame(const TalkPlaceLevel& level) {
        TalkFrame frame { .Kind = level.Kind, .Steps = &s_NoSteps };
        if (level.Kind == TalkFrameKind::Part) {
            const GUID other = GUID::FromString(level.OtherDialogue);
            const TalkDialogue& dialogue = other.IsValid() ? FindOrLoad(other) : *m_OwnDialogue;
            const Dialogue::Part* part = dialogue.FindPart(level.Part);
            return part ? std::optional(MakePartFrame(dialogue, *part)) : std::nullopt;
        }

        const auto below = std::find_if(m_Frames.rbegin(), m_Frames.rend(), [](const TalkFrame& other) { return other.Kind != TalkFrameKind::Effects; });
        if (below == m_Frames.rend() || below->Next == 0)
            return std::nullopt;

        const auto hasStep = [&](const std::vector<DialogueStep>& steps) { return level.Step.empty() || HasStep(steps, level.Step); };
        const DialogueStep& step = (*below->Steps)[below->Next - 1];
        frame.Effects = &step;
        if (level.Kind == TalkFrameKind::Then) {
            frame.Steps = &step.Then;
        } else if (level.Kind == TalkFrameKind::Else) {
            frame.Steps = &step.Else;
        } else if (level.Kind == TalkFrameKind::List) {
            const std::optional<int> list = FindSame(step.OneOf, level.Number, [](const std::vector<DialogueStep>&) { return true; }, hasStep);
            if (!list)
                return std::nullopt;

            frame.Number = *list;
            frame.Steps = &step.OneOf[*list];
        } else if (level.Kind == TalkFrameKind::Answer) {
            const auto isSame = [&](const DialogueAnswer& other) { return GetMark(other) == level.Answer; };
            const std::optional<int> answer = FindSame(step.Answers, level.Number, isSame, [&](const DialogueAnswer& other) { return hasStep(other.Then); });
            if (!answer)
                return std::nullopt;

            frame.Number = *answer;
            frame.Steps = &step.Answers[*answer].Then;
            frame.Effects = &step.Answers[*answer];
        }

        frame.Left = FindLeft(*frame.Effects, level.Left);
        return frame;
    }

    // From the lowest level up, so each one finds its step in the one below. If one is gone, all above it is gone too
    void RunningTalk::BeginAt(const TalkPlace& place) {
        const TalkPlaceFields& fields = place.GetFields();
        if (fields.Dialogue != m_Name) {
            LOG_ERR("[Dialogue] The place is one of %s, so %s begins at its start\n", fields.Dialogue.c_str(), m_Name.c_str());
            return;
        }

        const std::vector<TalkFrame> start = std::exchange(m_Frames, {});
        m_UsedUp = fields.UsedUp;
        for (const TalkPlaceLevel& level : fields.Levels) {
            std::optional<TalkFrame> frame = FindFrame(level);
            const std::optional<size_t> next = frame ? FindNextNumber(*frame->Steps, level) : std::nullopt;
            if (!next) {
                BeginPartAgain(level, frame, start);
                return;
            }

            frame->Next = *next;
            m_Frames.push_back(*frame);
            m_RepeatedStep = level.IsAgain ? level.Step : "";
        }

        m_BeganAt = place;
    }

    // The step is gone, or its part with it. Then the talk begins at its start
    void RunningTalk::BeginPartAgain(const TalkPlaceLevel& level, const std::optional<TalkFrame>& frame, const std::vector<TalkFrame>& start) {
        if (level.Kind == TalkFrameKind::Part && frame)
            m_Frames.push_back(*frame);
        while (!m_Frames.empty() && m_Frames.back().Kind != TalkFrameKind::Part)
            m_Frames.pop_back();

        const bool isPartGone = level.Kind == TalkFrameKind::Part && !frame;
        if (isPartGone || m_Frames.empty())
            m_Frames = start;

        m_Frames.back().Next = 0;
        m_RepeatedStep.clear();
        LOG_WRN("[Dialogue] %s has changed since the place was kept, and the step isn't there any more. The talk goes on at the beginning of the part %s\n", m_Name.c_str(), m_Frames.back().Part->Name.c_str());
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
