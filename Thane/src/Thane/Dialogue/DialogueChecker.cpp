#include "DialogueChecker.h"

#include <optional>
#include <string>
#include <utility>

#include <Core/ThaneCommon.h>

namespace Thane {
    LogStr( StepLeftOut, "a step is left out, because " );
    LogStr( NoSay,       "it needs a Say" );

    static std::optional<FileMistake> FindMistake(const DialogueStep& step) {
        if (step.Mistake)
            return step.Mistake;
        if (!step.Say)
            return FileMistake { step.Line, LogStr::NoSay };

        return std::nullopt;
    }

    // One with a mistake is left out as a whole. Without its If or its Once it would do what nobody wanted
    void DialogueChecker::LeaveOutMistakes(std::vector<DialogueStep>& steps) {
        std::vector<DialogueStep> kept;
        for (DialogueStep& step : steps) {
            if (const std::optional<FileMistake> mistake = FindMistake(step)) {
                m_Mistakes.push_back({ mistake->Line, LogStr::StepLeftOut + mistake->Problem });
                continue;
            }

            kept.push_back(std::move(step));
        }

        steps = std::move(kept);
    }
}
