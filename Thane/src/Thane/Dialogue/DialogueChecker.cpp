#include "DialogueChecker.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Dialogue/Dialogue.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

#include "DialogueWords.h"

namespace Thane {
    static const std::vector<std::string> s_WordsThatDoSomething = { Str::Say, Str::Answers, Str::Set, Str::Add, Str::Send, Str::Go, Str::Visit, Str::End };
    static const std::vector<std::pair<std::string, std::string>> s_NeededWords = { { Str::By, Str::Say }, { Str::Values, Str::Send }, { Str::Waits, Str::Send } };

    LogStr( StepLeftOut,      "a step is left out, because " );
    LogStr( AnswerLeftOut,    "an answer is left out, because " );
    LogStr( DoesNothing,      "it does nothing. It needs a word such as Say, Set or Go" );
    LogStr( Needs,            " needs " );
    LogStr( OnlyNumbers,      " can only be added to with a number" );
    LogStr( AfterGo,          "nothing comes back from Go, so Visit can't stand beside it" );
    LogStr( EndAlone,         "End needs a step of its own, after this one" );
    LogStr( SayBesideAnswers, "Say can't stand in one step with Answers" );

    LogStr( NoPart,           "there is no part " );
    LogStr( InDialogue,       " in the dialogue " );
    LogStr( NoDialogue,       "there is no dialogue with the ID " );
    LogStr( TalkEnds,         ", so the talk ends there" );

    static const UsedWord* FindWord(const StepOrAnswer& checked, const std::string& word) {
        const auto found = std::find_if(checked.UsedWords.begin(), checked.UsedWords.end(), [&](const UsedWord& used) { return used.Word == word; });
        return found != checked.UsedWords.end() ? &*found : nullptr;
    }

    static int GetLineOfWord(const StepOrAnswer& checked, const std::string& word) {
        const UsedWord* used = FindWord(checked, word);
        return used ? used->Line : checked.Line;
    }

    static std::optional<FileMistake> FindSharedMistake(const StepOrAnswer& checked) {
        for (const auto& [word, needed] : s_NeededWords) {
            if (FindWord(checked, word) && !FindWord(checked, needed))
                return FileMistake { GetLineOfWord(checked, word), word + LogStr::Needs + needed };
        }

        for (const VariableEffect& effect : checked.Add) {
            if (!std::holds_alternative<int>(effect.Value) && !std::holds_alternative<float>(effect.Value))
                return FileMistake { effect.Line, effect.Name + LogStr::OnlyNumbers };
        }

        if (checked.Go && checked.Visit)
            return FileMistake { GetLineOfWord(checked, Str::Visit), LogStr::AfterGo };

        return std::nullopt;
    }

    static std::optional<FileMistake> FindMistake(const DialogueStep& step) {
        if (step.Mistake)
            return step.Mistake;

        const size_t actions = std::count_if(s_WordsThatDoSomething.begin(), s_WordsThatDoSomething.end(), [&](const std::string& word) { return FindWord(step, word); });
        if (actions == 0)
            return FileMistake { step.Line, LogStr::DoesNothing };
        if (step.Ends && actions > 1)
            return FileMistake { GetLineOfWord(step, Str::End), LogStr::EndAlone };
        if (step.Say && FindWord(step, Str::Answers))
            return FileMistake { GetLineOfWord(step, Str::Say), LogStr::SayBesideAnswers };
        if (FindWord(step, Str::Answers) && step.Answers.empty())
            return FileMistake { GetLineOfWord(step, Str::Answers), LogStr::NoAnswers };

        return FindSharedMistake(step);
    }

    static std::optional<FileMistake> FindMistake(const DialogueAnswer& answer) {
        return answer.Mistake ? answer.Mistake : FindSharedMistake(answer);
    }

    // Reads only the names. Loading it could go round in a circle, because two dialogues may visit each other
    static std::vector<std::string> ReadPartNames(const AssetEntry& dialogue) {
        std::vector<std::string> names;
        YAML::Node data;
        const bool isRead = AssetFile::ReadData(AssetManager::GetAssetFolder() / std::filesystem::u8path(dialogue.Path), data);
        if (!isRead || !data.IsMap())
            return names;

        const YAML::Node parts = FindFirstWithValue(data, Str::Parts);
        if (parts.IsMap()) {
            for (const auto& part : parts)
                names.push_back(ReadText(part.first));
        }

        return names;
    }

    // Null if there is no such dialogue
    const DialogueChecker::OtherDialogue* DialogueChecker::FindOther(const GUID& id) {
        if (const auto known = m_OthersByID.find(id); known != m_OthersByID.end())
            return &known->second;

        for (const AssetEntry& entry : AssetManager::GetAll()) {
            if (entry.Header.ID == id && entry.Header.Type == Dialogue::TypeName)
                return &(m_OthersByID[id] = { entry.Path, ReadPartNames(entry) });
        }

        return nullptr;
    }

    // No names at all means that the other one couldn't be read. Its own errors tell of that
    void DialogueChecker::CheckTarget(const DialogueTarget& target, int line) {
        const OtherDialogue* other = target.Dialogue.IsValid() ? FindOther(target.Dialogue) : nullptr;
        if (target.Dialogue.IsValid() && !other) {
            m_WrongNames.push_back({ line, LogStr::NoDialogue + target.Dialogue.ToString() + LogStr::TalkEnds });
            return;
        }

        const std::vector<std::string>& names = other ? other->PartNames : m_PartNames;
        const bool isThere = names.empty() || std::find(names.begin(), names.end(), target.Part) != names.end();
        if (!isThere)
            m_WrongNames.push_back({ line, LogStr::NoPart + target.Part + (other ? LogStr::InDialogue + other->Path : "") + LogStr::TalkEnds + SuggestClosest(target.Part, names) });
    }

    // A wrong name leaves nothing out
    void DialogueChecker::CheckNames(const StepOrAnswer& checked) {
        if (checked.Go)
            CheckTarget(*checked.Go, GetLineOfWord(checked, Str::Go));
        if (checked.Visit)
            CheckTarget(*checked.Visit, GetLineOfWord(checked, Str::Visit));
    }

    // One with a mistake is left out as a whole. Without its If or its Once it would do what nobody wanted
    template<typename T>
    void DialogueChecker::KeepRightOnes(std::vector<T>& list, const char* leftOut) {
        std::vector<T> kept;
        for (T& checked : list) {
            if (const std::optional<FileMistake> mistake = FindMistake(checked)) {
                m_Mistakes.push_back({ mistake->Line, leftOut + mistake->Problem });
                continue;
            }

            CheckNames(checked);
            CheckInside(checked);
            kept.push_back(std::move(checked));
        }

        list = std::move(kept);
    }

    void DialogueChecker::CheckInside(DialogueAnswer& answer) {
        LeaveOutMistakes(answer.Then);
    }

    void DialogueChecker::CheckInside(DialogueStep& step) {
        KeepRightOnes(step.Answers, LogStr::AnswerLeftOut);
    }

    void DialogueChecker::LeaveOutMistakes(std::vector<DialogueStep>& steps) {
        KeepRightOnes(steps, LogStr::StepLeftOut);
    }
}
