#include "StepMarks.h"

#include <algorithm>

#include <Core/ThaneCommon.h>

#include "DialogueWords.h"

namespace Thane {
    LogStr( Colon, ": " );

    // What a line or an answer is remembered by. A step that is added above it doesn't change that
    const std::string& GetMark(const DialogueAnswer& answer) {
        return answer.Name.empty() ? answer.Say.GetIDOrWords() : answer.Name;
    }

    const std::string& GetMark(const DialogueStep& step) {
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
    std::string DescribeStep(const DialogueStep& step) {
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

    bool IsLineOrAnswers(const DialogueStep& step, const std::string& description) {
        return (step.Say || !step.Answers.empty()) && IsStep(step, description);
    }

    // It is the step, or it has it inside. So a step around a line is found by that line, whatever else is added to it
    bool IsOrHasStep(const DialogueStep& step, const std::string& description) {
        const std::vector<const std::vector<DialogueStep>*> lists = GetListsInside(step);
        return IsStep(step, description) || std::any_of(lists.begin(), lists.end(), [&](const std::vector<DialogueStep>* list) { return HasStep(*list, description); });
    }

    bool HasStep(const std::vector<DialogueStep>& steps, const std::string& description) {
        return std::any_of(steps.begin(), steps.end(), [&](const DialogueStep& step) { return IsOrHasStep(step, description); });
    }
}
