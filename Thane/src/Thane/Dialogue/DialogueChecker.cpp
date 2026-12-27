#include "DialogueChecker.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Dialogue/Dialogue.h>
#include <Dialogue/Dialogues.h>
#include <Storage/KnownVariables.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

#include "DialogueWords.h"
#include "StepMarks.h"

namespace Thane {
    static const std::vector<std::string> s_WordsThatDoSomething = { Str::Say, Str::Answers, Str::Then, Str::Else, Str::OneOf, Str::Set, Str::Add, Str::Send, Str::JumpTo, Str::Visit, Str::End };
    static const std::vector<std::string> s_WordsForOneStep = { Str::Then, Str::Else, Str::OneOf, Str::Answers, Str::Say };
    static const std::vector<std::pair<std::string, std::string>> s_NeededWords = { { Str::By, Str::Say }, { Str::Else, Str::If }, { Str::Pick, Str::OneOf }, { Str::Reason, Str::If }, { Str::Values, Str::Send }, { Str::Waits, Str::Send } };

    LogStr( ThePart,          "the part " );
    LogStr( StepNumber,       "step " );
    LogStr( AnswerNumber,     "answer " );
    LogStr( ListNumber,       "list " );

    LogStr( StepLeftOut,      "a step is left out, because " );
    LogStr( AnswerLeftOut,    "an answer is left out, because " );
    LogStr( DoesNothing,      "it does nothing. It needs a word such as Say, Set or JumpTo" );
    LogStr( NothingInCode,    "it does nothing. Words such as If and Once come after the step they belong to, and Step() needs one behind it" );
    LogStr( Twice,            " is in it twice. In code a new step begins with Step()" );
    LogStr( NoWord,           " needs a word" );
    LogStr( Needs,            " needs " );
    LogStr( OnlyNumbers,      " can only be added to with a number" );
    LogStr( AfterJump,        "nothing comes back from JumpTo, so what comes after it can't stand beside it: " );
    LogStr( NotBeside,        " can't stand in one step with " );
    LogStr( NoCondition,      "If needs a condition, such as { Gold: 3 }, and also each map in a list of them" );
    LogStr( NoName,           "Once needs a Name beside it, because there are no words to know it by" );
    LogStr( NoOrderName,      "OneOf needs a Name beside it, because Next and Shuffled remember where they are" );
    LogStr( NoWait,           "Seconds needs Say or Answers" );

    LogStr( NoPart,           "there is no part " );
    LogStr( InDialogue,       " in the dialogue " );
    LogStr( NoDialogue,       "there is no dialogue with the ID " );
    LogStr( TalkEnds,         ", so the talk ends there" );
    LogStr( IsQuestion,       " is a question to the game, so it can't be changed" );
    LogStr( Is,               " is " );
    LogStr( CantSet,          ", and can't be set to " );
    LogStr( CantAdd,          ", and can't be added to with " );
    LogStr( NoSpeaker,        " isn't a row in the table of the speakers" );
    LogStr( SharedName,       " is already the Name of another one that remembers something, and they would share it" );
    LogStr( SharedWords,      " is in this dialogue twice with the same Once, so both would be used up together. Give each a Name of its own" );

    static const UsedWord* FindWord(const StepOrAnswer& checked, const std::string& word) {
        const auto found = std::find_if(checked.UsedWords.begin(), checked.UsedWords.end(), [&](const UsedWord& used) { return used.Word == word; });
        return found != checked.UsedWords.end() ? &*found : nullptr;
    }

    static int GetLineOfWord(const StepOrAnswer& checked, const std::string& word) {
        const UsedWord* used = FindWord(checked, word);
        return used ? used->Line : checked.Line;
    }

    static std::optional<FileMistake> FindNeededWord(const StepOrAnswer& checked, const std::string& word, const std::string& needed) {
        const bool isMissing = FindWord(checked, word) && !FindWord(checked, needed);
        return isMissing ? std::optional(FileMistake { GetLineOfWord(checked, word), word + LogStr::Needs + needed }) : std::nullopt;
    }

    static std::string FindSecondName(const std::vector<VariableEffect>& effects) {
        std::set<std::string> names;
        for (const VariableEffect& effect : effects) {
            if (!names.insert(effect.Name).second)
                return effect.Name;
        }

        return "";
    }

    static bool HasEmptyName(const std::vector<VariableEffect>& effects) {
        return std::any_of(effects.begin(), effects.end(), [](const VariableEffect& effect) { return effect.Name.empty(); });
    }

    // What a file can't have, because its reader has refused it. Saved like this, it would be left out at the next load
    static std::string FindProblemOfCode(const StepOrAnswer& checked) {
        std::set<std::string> words;
        for (const UsedWord& used : checked.UsedWords) {
            if (!words.insert(used.Word).second)
                return used.Word + LogStr::Twice;
        }

        const std::pair<const char*, bool> emptyWords[] = {
            { Str::Name,  FindWord(checked, Str::Name) && checked.Name.empty() },
            { Str::Set,   HasEmptyName(checked.Set) },
            { Str::Add,   HasEmptyName(checked.Add) },
            { Str::Send,  checked.Send && checked.Send->Name.empty() },
            { Str::Values, checked.Send && checked.Send->Values.Has("") },
            { Str::JumpTo,    checked.JumpTo && checked.JumpTo->Part.empty() },
            { Str::Visit, checked.Visit && checked.Visit->Part.empty() },
            { Str::Notes, checked.Notes.contains("") }
        };
        for (const auto& [word, isEmpty] : emptyWords) {
            if (isEmpty)
                return word + std::string(LogStr::NoWord);
        }

        for (const std::vector<VariableEffect>* effects : { &checked.Set, &checked.Add }) {
            if (const std::string name = FindSecondName(*effects); !name.empty())
                return name + LogStr::Twice;
        }

        return checked.If.FindSaveProblem();
    }

    static std::optional<FileMistake> FindSharedMistake(const StepOrAnswer& checked, bool hasWords) {
        for (const auto& [word, needed] : s_NeededWords) {
            if (const std::optional<FileMistake> mistake = FindNeededWord(checked, word, needed))
                return mistake;
        }

        if (FindWord(checked, Str::If) && checked.If.AreAlwaysTrue())
            return FileMistake { GetLineOfWord(checked, Str::If), LogStr::NoCondition };
        if (checked.Once && checked.Name.empty() && !hasWords)
            return FileMistake { GetLineOfWord(checked, Str::Once), LogStr::NoName };

        for (const VariableEffect& effect : checked.Add) {
            if (!Variables::IsNumber(effect.Value))
                return FileMistake { effect.Line, effect.Name + LogStr::OnlyNumbers };
        }

        if (const std::string problem = FindProblemOfCode(checked); !problem.empty())
            return FileMistake { checked.Line, problem };

        const char* afterJump = checked.Visit ? Str::Visit : checked.Ends ? Str::End : nullptr;
        if (checked.JumpTo && afterJump)
            return FileMistake { GetLineOfWord(checked, afterJump), LogStr::AfterJump + std::string(afterJump) };

        return std::nullopt;
    }

    static std::optional<FileMistake> FindSecondAction(const DialogueStep& step) {
        std::string first;
        for (const std::string& word : s_WordsForOneStep) {
            const bool isElseOfThen = word == Str::Else && first == Str::Then;
            if (FindWord(step, word) && !first.empty() && !isElseOfThen)
                return FileMistake { GetLineOfWord(step, word), word + LogStr::NotBeside + first };
            if (FindWord(step, word))
                first = word;
        }

        return std::nullopt;
    }

    static std::optional<FileMistake> FindMistake(const DialogueStep& step) {
        if (step.Mistake)
            return step.Mistake;

        const bool doesNothing = std::none_of(s_WordsThatDoSomething.begin(), s_WordsThatDoSomething.end(), [&](const std::string& word) { return FindWord(step, word); });
        if (doesNothing)
            return FileMistake { step.Line, step.Line > 0 ? LogStr::DoesNothing : LogStr::NothingInCode };
        if (const std::optional<FileMistake> mistake = FindSharedMistake(step, step.Say && *step.Say != Text()))
            return mistake;
        if (const std::optional<FileMistake> mistake = FindNeededWord(step, Str::Then, Str::If))
            return mistake;
        if (const std::optional<FileMistake> mistake = FindSecondAction(step))
            return mistake;

        if (FindWord(step, Str::Answers) && step.Answers.empty())
            return FileMistake { GetLineOfWord(step, Str::Answers), LogStr::NoAnswers };

        if (FindWord(step, Str::OneOf) && step.OneOf.empty())
            return FileMistake { GetLineOfWord(step, Str::OneOf), LogStr::NoLists };
        if (step.Pick != PickOrder::Random && step.Name.empty())
            return FileMistake { GetLineOfWord(step, Str::Pick), LogStr::NoOrderName };

        const char* list = FindWord(step, Str::Then) ? Str::Then : Str::Else;
        if (FindWord(step, list) && step.Then.empty() && step.Else.empty())
            return FileMistake { GetLineOfWord(step, list), list + std::string(LogStr::NoSteps) };

        const bool canWait = step.Say || FindWord(step, Str::Answers);
        if (step.Seconds && !canWait)
            return FileMistake { GetLineOfWord(step, Str::Seconds), LogStr::NoWait };
        if (step.Seconds && (!std::isfinite(*step.Seconds) || *step.Seconds <= 0.0f))
            return FileMistake { GetLineOfWord(step, Str::Seconds), LogStr::NoSeconds };

        return std::nullopt;
    }

    static std::optional<FileMistake> FindMistake(const DialogueAnswer& answer) {
        return answer.Mistake ? answer.Mistake : FindSharedMistake(answer, answer.Say != Text());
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

    // Steps that are made in code have no line, so the place says where they are
    void DialogueChecker::Report(std::vector<FileMistake>& mistakes, const FileMistake& mistake) const {
        std::string place;
        for (const std::string& part : m_Place)
            place += (place.empty() ? "" : ", ") + part;

        mistakes.push_back(mistake.Line > 0 ? mistake : FileMistake { 0, place + ": " + mistake.Problem });
    }

    // No names at all means that the other one couldn't be read. Its own errors tell of that
    void DialogueChecker::CheckTarget(const DialogueTarget& target, int line) {
        const OtherDialogue* other = target.Dialogue.IsValid() ? FindOther(target.Dialogue) : nullptr;
        if (target.Dialogue.IsValid() && !other) {
            Report(m_WrongNamesOfProject, { line, LogStr::NoDialogue + target.Dialogue.ToString() + LogStr::TalkEnds });
            return;
        }

        const std::vector<std::string>& names = other ? other->PartNames : *m_PartNames;
        const bool isThere = names.empty() || std::find(names.begin(), names.end(), target.Part) != names.end();
        if (!isThere)
            Report(other ? m_WrongNamesOfProject : m_WrongNames, { line, LogStr::NoPart + target.Part + (other ? LogStr::InDialogue + other->Path : "") + LogStr::TalkEnds + SuggestClosest(target.Part, names) });
    }

    void DialogueChecker::CheckEffects(const std::vector<VariableEffect>& effects, const Conditions::KnownNames& known, const char* cant) {
        for (const VariableEffect& effect : effects) {
            const auto found = known.find(effect.Name);

            std::string problem;
            if (found == known.end())
                problem = Conditions::DescribeUnknown(effect.Name, known);
            else if (Dialogues::IsQuestion(effect.Name))
                problem = effect.Name + LogStr::IsQuestion;
            else if (found->second && !KnownVariables::ConvertToKind(effect.Value, *found->second))
                problem = effect.Name + LogStr::Is + Variables::DescribeKind(*found->second) + cant + Variables::DescribeKind(effect.Value);

            if (!problem.empty())
                Report(m_WrongNamesOfProject, { effect.Line, problem });
        }
    }

    // The names are only asked for when a step uses one, because this can load every data table. There are none if a table has mistakes
    void DialogueChecker::CheckVariables(const StepOrAnswer& checked) {
        const bool usesVariables = FindWord(checked, Str::If) || !checked.Set.empty() || !checked.Add.empty();
        if (!usesVariables)
            return;

        if (!m_KnownVariables)
            m_KnownVariables.emplace(Dialogues::GetKnownNames());

        const std::optional<Conditions::KnownNames>& known = *m_KnownVariables;
        if (!known)
            return;

        for (const FileMistake& mistake : checked.If.FindMistakes(*known))
            Report(m_WrongNamesOfProject, mistake);

        CheckEffects(checked.Set, *known, LogStr::CantSet);
        CheckEffects(checked.Add, *known, LogStr::CantAdd);
    }

    // A wrong name leaves nothing out
    void DialogueChecker::CheckNames(const StepOrAnswer& checked) {
        CheckVariables(checked);
        if (checked.JumpTo)
            CheckTarget(*checked.JumpTo, GetLineOfWord(checked, Str::JumpTo));
        if (checked.Visit)
            CheckTarget(*checked.Visit, GetLineOfWord(checked, Str::Visit));
    }

    static bool Remembers(const DialogueAnswer& answer) {
        return answer.Once.has_value();
    }

    static bool Remembers(const DialogueStep& step) {
        return step.Once || step.Pick != PickOrder::Random;
    }

    // What has no Name is remembered by its words, so two "Yes." with the same Once would be used up together
    void DialogueChecker::CheckMarkIsFree(const StepOrAnswer& checked, const std::string& mark) {
        const bool hasFreeName = checked.Name.empty() || m_NamesThatRemember.insert(checked.Name).second;
        const bool hasFreeMark = !checked.Once || m_UsedUpMarks.insert({ *checked.Once, mark }).second;

        if (!hasFreeName)
            Report(m_WrongNames, { GetLineOfWord(checked, Str::Name), checked.Name + LogStr::SharedName });
        else if (!hasFreeMark)
            Report(m_WrongNames, { GetLineOfWord(checked, Str::Once), mark + LogStr::SharedWords });
    }

    struct PlaceScope {
        PlaceScope(std::vector<std::string>& places, const std::string& place) : Places(places) { Places.push_back(place); }
        ~PlaceScope() { Places.pop_back(); }

        std::vector<std::string>& Places;
    };

    static std::string ListUsedWords(const StepOrAnswer& checked) {
        std::string words;
        for (const UsedWord& used : checked.UsedWords)
            words += (words.empty() ? " (" : ", ") + used.Word;

        return words.empty() ? "" : words + ")";
    }

    // One with a mistake is left out as a whole. Without its If or its Once it would do what nobody wanted
    template<typename T>
    void DialogueChecker::KeepRightOnes(std::vector<T>& list, const char* name, const char* leftOut) {
        std::vector<T> kept;
        for (size_t i = 0; i < list.size(); i++) {
            T& checked = list[i];
            const PlaceScope scope(m_Place, name + std::to_string(i + 1) + ListUsedWords(checked));
            if (const std::optional<FileMistake> mistake = FindMistake(checked)) {
                Report(m_Mistakes, { mistake->Line, leftOut + mistake->Problem });
                continue;
            }

            if (m_PartNames)
                CheckNames(checked);
            if (Remembers(checked))
                CheckMarkIsFree(checked, GetMark(checked));

            if (CheckInside(checked))
                kept.push_back(std::move(checked));
        }

        list = std::move(kept);
    }

    bool DialogueChecker::CheckInside(DialogueAnswer& answer) {
        LeaveOutInside(Str::Then, answer.Then);
        return true;
    }

    // False if it had answers and none is left. Then the step is left out too, and each answer has told its own mistake
    bool DialogueChecker::CheckInside(DialogueStep& step) {
        const bool hadAnswers = !step.Answers.empty();
        const bool isUnknown = m_Speakers && !step.By.empty() && std::find(m_Speakers->begin(), m_Speakers->end(), step.By) == m_Speakers->end();
        if (isUnknown)
            Report(m_WrongNamesOfProject, { GetLineOfWord(step, Str::By), step.By + LogStr::NoSpeaker + SuggestClosest(step.By, *m_Speakers) });

        KeepRightOnes(step.Answers, LogStr::AnswerNumber, LogStr::AnswerLeftOut);
        LeaveOutInside(Str::Then, step.Then);
        LeaveOutInside(Str::Else, step.Else);
        for (size_t i = 0; i < step.OneOf.size(); i++)
            LeaveOutInside(LogStr::ListNumber + std::to_string(i + 1), step.OneOf[i]);

        return !hadAnswers || !step.Answers.empty();
    }

    void DialogueChecker::LeaveOutInside(const std::string& place, std::vector<DialogueStep>& steps) {
        const PlaceScope scope(m_Place, place);
        KeepRightOnes(steps, LogStr::StepNumber, LogStr::StepLeftOut);
    }

    void DialogueChecker::LeaveOutMistakes(const std::string& part, std::vector<DialogueStep>& steps) {
        LeaveOutInside(LogStr::ThePart + part, steps);
    }
}
