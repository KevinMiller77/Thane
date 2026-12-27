#pragma once

#include <string>
#include <vector>

#include <Dialogue/DialogueStep.h>

namespace Thane {
    const std::string& GetMark(const DialogueAnswer& answer);
    const std::string& GetMark(const DialogueStep& step);

    std::vector<const std::vector<DialogueStep>*> GetListsInside(const DialogueStep& step);

    std::string DescribeStep(const DialogueStep& step);
    bool IsLineOrAnswers(const DialogueStep& step, const std::string& description);
    bool IsOrHasStep(const DialogueStep& step, const std::string& description);
    bool HasStep(const std::vector<DialogueStep>& steps, const std::string& description);
}
