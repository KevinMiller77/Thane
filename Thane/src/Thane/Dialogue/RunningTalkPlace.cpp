#include "RunningTalk.h"

#include <algorithm>
#include <utility>

#include <Utils/Logging.h>

#include "StepMarks.h"

namespace Thane {
    // Where it began, until its first step. Waiting at a line, that line comes again, and a message that still waits is sent again. Otherwise it goes on after what has just happened.
    // From the innermost level out, because all around it are known by it.
    // The line comes along if it isn't said again, because answers are shown with the one before them
    TalkPlace RunningTalk::GetPlace() const {
        if (!m_BeganAt.IsEmpty())
            return m_BeganAt;

        TalkPlaceFields place { .Dialogue = m_Name, .UsedUp = m_UsedUp };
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

        const bool comesAgain = !m_FramesAtLine.empty() && (*m_FramesAtLine.back().Steps)[m_FramesAtLine.back().Next - 1].Say;
        if (!comesAgain)
            place.Line = { m_Line.Words, m_Line.Speaker, m_Line.Notes, m_Line.WasSeen };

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
        TalkFrame frame { .Kind = level.Kind };
        if (level.Kind == TalkFrameKind::Part) {
            const GUID other = GUID::FromString(level.OtherDialogue);
            const TalkDialogue& dialogue = other.IsValid() ? FindOrLoad(other) : *m_OwnDialogue;
            const Dialogue::Part* part = dialogue.FindPart(level.Part);
            return part ? std::optional(TalkFrame::MakeForPart(dialogue, *part)) : std::nullopt;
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

        const KeptLine& line = fields.Line;
        m_Line = { line.Words, line.Speaker, FindSpeaker(line.Speaker), line.Notes, line.WasSeen };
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
}
