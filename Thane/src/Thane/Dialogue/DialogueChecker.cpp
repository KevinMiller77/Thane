#include "DialogueChecker.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "DialogueWords.h"

namespace Thane {
    static const std::vector<std::string> s_WordsThatDoSomething = { Str::Say, Str::Set, Str::Add, Str::Send };
    static const std::vector<std::pair<std::string, std::string>> s_NeededWords = { { Str::By, Str::Say }, { Str::Values, Str::Send }, { Str::Waits, Str::Send } };

    LogStr( StepLeftOut, "a step is left out, because " );
    LogStr( DoesNothing, "it does nothing. It needs a word such as Say, Set or Send" );
    LogStr( Needs,       " needs " );
    LogStr( OnlyNumbers, " can only be added to with a number" );

    static const UsedWord* FindWord(const StepOrAnswer& checked, const std::string& word) {
        const auto found = std::find_if(checked.UsedWords.begin(), checked.UsedWords.end(), [&](const UsedWord& used) { return used.Word == word; });
        return found != checked.UsedWords.end() ? &*found : nullptr;
    }

    static std::optional<FileMistake> FindSharedMistake(const StepOrAnswer& checked) {
        for (const auto& [word, needed] : s_NeededWords) {
            const UsedWord* used = FindWord(checked, word);
            if (used && !FindWord(checked, needed))
                return FileMistake { used->Line, word + LogStr::Needs + needed };
        }

        for (const VariableEffect& effect : checked.Add) {
            if (!std::holds_alternative<int>(effect.Value) && !std::holds_alternative<float>(effect.Value))
                return FileMistake { effect.Line, effect.Name + LogStr::OnlyNumbers };
        }

        return std::nullopt;
    }

    static std::optional<FileMistake> FindMistake(const DialogueStep& step) {
        if (step.Mistake)
            return step.Mistake;
        if (std::none_of(s_WordsThatDoSomething.begin(), s_WordsThatDoSomething.end(), [&](const std::string& word) { return FindWord(step, word); }))
            return FileMistake { step.Line, LogStr::DoesNothing };

        return FindSharedMistake(step);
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
