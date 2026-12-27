#include "DialogueReader.h"

#include <algorithm>
#include <set>

#include <Asset/FileMistakes.h>
#include <Storage/VariablesYAML.h>
#include <Utils/EnumNames.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

#include "DialogueWords.h"

namespace Thane {
    static const std::vector<std::string> s_SharedWords = { Str::Name, Str::If, Str::Once, Str::Set, Str::Add, Str::Send, Str::Values, Str::Waits, Str::JumpTo, Str::Visit, Str::End, Str::Notes };
    static const std::vector<std::string> s_InStep = { Str::Say, Str::Then };
    static const std::vector<std::string> s_InAnswer = { Str::Say, Str::Reason, Str::Then };
    static const std::vector<std::string> s_OnlyInStep = { Str::By, Str::Answers, Str::Seconds, Str::Else, Str::OneOf, Str::Pick };

    static const std::vector<std::string> s_TextWords = { Str::ID, Str::Text, Str::Values };
    static const std::vector<std::string> s_TargetWords = { Str::Dialogue, Str::Part };

    LogStr( NoMap,       "it isn't a map such as { Say: Hello }" );
    LogStr( UnknownWord, " isn't known in it" );
    LogStr( NoComma,     " isn't known in it. Words with a comma in them need quotes around them" );
    LogStr( NotOnAnswer, " can't stand on an answer. Put it into its Then" );
    LogStr( InItself,    "it stands in itself, and would never end" );
    LogStr( NoSay,       "it needs a Say" );
    LogStr( Twice,       " is in it twice" );
    LogStr( NoValue,     " has no value" );
    LogStr( NoQuotes,    " needs quotes around words that begin with ! or {" );
    LogStr( NoWord,      " needs a word" );
    LogStr( NoChoice,    " can't be " );
    LogStr( TrueOrFalse," is true or false" );
    LogStr( NoEffects,   " needs names and values, such as { Gold: 20 }" );
    LogStr( WrongTarget, " needs the name of a part, or { Dialogue: <its ID>, Part: Shop }" );
    LogStr( NotFalse,    "End can't be false. Leave it out" );
    LogStr( WrongNotes,  "Notes are a map of words, such as { Mood: Angry }" );

    static YAML::RepresentationException MakeMistake(const YAML::Node& where, const std::string& problem) {
        return YAML::RepresentationException(where.Mark(), problem);
    }

    // So a misspelled If can't be overlooked, or a step would run that shouldn't
    static void CheckWords(const YAML::Node& saved, const std::vector<std::string>& known) {
        std::vector<std::string> missing = known;
        for (const auto& entry : saved)
            std::erase(missing, ReadText(entry.first));

        std::set<std::string> found;
        for (const auto& entry : saved) {
            const std::string word = ReadText(entry.first);
            if (std::find(known.begin(), known.end(), word) == known.end())
                throw MakeMistake(entry.first, word + (IsMissing(entry.second) ? LogStr::NoComma : LogStr::UnknownWord + SuggestClosest(word, missing)));
            if (!found.insert(word).second)
                throw MakeMistake(entry.first, word + LogStr::Twice);
            if (HasOwnTag(entry.first) || HasOwnTag(entry.second))
                throw MakeMistake(entry.first, word + LogStr::NoQuotes);
            if (IsMissing(entry.second))
                throw MakeMistake(entry.first, word + LogStr::NoValue);
        }
    }

    static std::vector<std::string> Join(std::vector<std::string> words, const std::vector<std::string>& others) {
        words.insert(words.end(), others.begin(), others.end());
        return words;
    }

    static std::string ReadWord(const YAML::Node& saved, const std::string& word) {
        const std::string text = ReadText(saved);
        if (text.empty())
            throw MakeMistake(saved, word + LogStr::NoWord);

        return text;
    }

    static bool ReadBool(const YAML::Node& saved, const std::string& word) {
        bool isTrue = false;
        if (!saved.IsScalar() || !YAML::convert<bool>::decode(saved, isTrue))
            throw MakeMistake(saved, word + LogStr::TrueOrFalse);

        return isTrue;
    }

    static float ReadSeconds(const YAML::Node& saved) {
        float seconds = 0.0f;
        if (!YAML::convert<float>::decode(saved, seconds))
            throw MakeMistake(saved, LogStr::NoSeconds);

        return seconds;
    }

    template<typename T>
    static T ReadChoice(const YAML::Node& saved, const std::string& word) {
        T choice {};
        if (FindByName(GetEnumNames<T>(), ReadText(saved), choice))
            return choice;

        std::vector<std::string> names;
        for (const auto& [value, name] : GetEnumNames<T>())
            names.push_back(name);

        throw MakeMistake(saved, word + LogStr::NoChoice + ReadText(saved) + SuggestClosest(ReadText(saved), names));
    }

    static std::vector<YAML::Node> s_OpenNodes;

    struct OpenNodeScope {
        explicit OpenNodeScope(const YAML::Node& node) { s_OpenNodes.push_back(node); }
        ~OpenNodeScope() { s_OpenNodes.pop_back(); }
    };

    // With & and * a file can put a step or a text into itself
    static bool IsInItself(const YAML::Node& saved) {
        return std::any_of(s_OpenNodes.begin(), s_OpenNodes.end(), [&](const YAML::Node& open) { return open.is(saved); });
    }

    // Text itself takes the first of two values with one name and drops a tag, both without a word. A value can be a text too
    static void CheckText(const YAML::Node& saved) {
        if (!saved.IsMap())
            return;
        if (IsInItself(saved))
            throw MakeMistake(saved, LogStr::InItself);

        const OpenNodeScope scope(saved);
        CheckWords(saved, s_TextWords);

        const YAML::Node values = saved[Str::Values];
        if (!values || !values.IsMap())
            return;

        std::set<std::string> names;
        for (const auto& entry : values) {
            const std::string name = ReadWord(entry.first, Str::Values);
            if (HasOwnTag(entry.first) || HasOwnTag(entry.second))
                throw MakeMistake(entry.first, name + LogStr::NoQuotes);
            if (IsMissing(entry.second))
                throw MakeMistake(entry.first, name + LogStr::NoValue);
            if (!names.insert(name).second)
                throw MakeMistake(entry.first, name + LogStr::Twice);

            CheckText(entry.second);
        }
    }

    // For YAML, {Gold} without quotes is a map in which Gold has no value
    static Text ReadSpokenWords(const YAML::Node& saved, const std::string& word) {
        const bool isNameInBraces = saved.IsMap() && saved.size() == 1 && IsMissing(saved.begin()->second);
        if (isNameInBraces && ReadText(saved.begin()->first) != Str::ID)
            throw MakeMistake(saved, word + LogStr::NoQuotes);

        CheckText(saved);

        Text words;
        words.Load(saved);

        return words;
    }

    static std::vector<VariableEffect> ReadEffects(const YAML::Node& saved, const std::string& word) {
        if (!saved.IsMap() || saved.size() == 0)
            throw MakeMistake(saved, word + LogStr::NoEffects);

        std::vector<VariableEffect> effects;
        std::set<std::string> names;
        for (const auto& entry : saved) {
            const std::string name = ReadWord(entry.first, word);
            const std::optional<Variables::Value> value = ReadVariable(entry.second);
            if (HasOwnTag(entry.first) || HasOwnTag(entry.second))
                throw MakeMistake(entry.first, name + LogStr::NoQuotes);
            if (!value)
                throw MakeMistake(entry.first, name + LogStr::NoValue);
            if (!names.insert(name).second)
                throw MakeMistake(entry.first, name + LogStr::Twice);

            effects.push_back({ name, *value, GetLineInFile(entry.first) });
        }

        return effects;
    }

    static DialogueMessage ReadMessage(const YAML::Node& saved) {
        DialogueMessage message;
        message.Name = ReadWord(saved[Str::Send], Str::Send);

        if (saved[Str::Values]) {
            for (const VariableEffect& value : ReadEffects(saved[Str::Values], Str::Values))
                message.Values.Set(value.Name, value.Value);
        }

        if (saved[Str::Waits])
            message.Waits = ReadBool(saved[Str::Waits], Str::Waits);

        return message;
    }

    static DialogueTarget ReadTarget(const YAML::Node& saved, const std::string& word) {
        if (!saved.IsMap())
            return { GUID(), ReadWord(saved, word) };

        CheckWords(saved, s_TargetWords);
        const DialogueTarget target { GUID::FromString(ReadText(saved[Str::Dialogue])), ReadText(saved[Str::Part]) };
        if (!target.Dialogue.IsValid() || target.Part.empty())
            throw MakeMistake(saved, word + LogStr::WrongTarget);

        return target;
    }

    std::map<std::string, std::string> ReadNotes(const YAML::Node& saved) {
        if (!saved.IsMap())
            throw MakeMistake(saved, LogStr::WrongNotes);

        std::map<std::string, std::string> notes;
        for (const auto& entry : saved) {
            const std::string name = ReadText(entry.first);
            if (name.empty() || !entry.second.IsScalar() || HasOwnTag(entry.first) || HasOwnTag(entry.second))
                throw MakeMistake(entry.first, LogStr::WrongNotes);
            if (!notes.insert({ name, ReadText(entry.second) }).second)
                throw MakeMistake(entry.first, name + LogStr::Twice);
        }

        return notes;
    }

    static void ReadShared(StepOrAnswer& read, const YAML::Node& saved) {
        for (const auto& entry : saved)
            read.UsedWords.push_back({ ReadText(entry.first), GetLineInFile(entry.first) });

        if (saved[Str::Name])
            read.Name = ReadWord(saved[Str::Name], Str::Name);
        if (saved[Str::If])
            read.If.Load(saved[Str::If]);
        if (saved[Str::Once])
            read.Once = ReadChoice<Once>(saved[Str::Once], Str::Once);

        if (saved[Str::Set])
            read.Set = ReadEffects(saved[Str::Set], Str::Set);
        if (saved[Str::Add])
            read.Add = ReadEffects(saved[Str::Add], Str::Add);
        if (saved[Str::Send])
            read.Send = ReadMessage(saved);
        if (saved[Str::JumpTo])
            read.JumpTo = ReadTarget(saved[Str::JumpTo], Str::JumpTo);
        if (saved[Str::Visit])
            read.Visit = ReadTarget(saved[Str::Visit], Str::Visit);

        read.Ends = saved[Str::End] && ReadBool(saved[Str::End], Str::End);
        if (saved[Str::End] && !read.Ends)
            throw MakeMistake(saved[Str::End], LogStr::NotFalse);

        if (saved[Str::Notes])
            read.Notes = ReadNotes(saved[Str::Notes]);
    }

    static std::vector<DialogueStep> ReadList(const YAML::Node& saved, const std::string& word) {
        if (!saved[word])
            return {};
        if (!saved[word].IsSequence())
            throw MakeMistake(saved[word], word + LogStr::NoSteps);

        return ReadSteps(saved[word]);
    }

    // The closest known word would be the wrong advice for one that a step knows
    static void CheckHasNoStepWord(const YAML::Node& saved) {
        for (const auto& entry : saved) {
            const std::string word = ReadText(entry.first);
            if (std::find(s_OnlyInStep.begin(), s_OnlyInStep.end(), word) != s_OnlyInStep.end())
                throw MakeMistake(entry.first, word + LogStr::NotOnAnswer);
        }
    }

    static void ReadAnswer(DialogueAnswer& answer, const YAML::Node& saved) {
        CheckHasNoStepWord(saved);
        CheckWords(saved, Join(s_InAnswer, s_SharedWords));
        if (!saved[Str::Say])
            throw MakeMistake(saved, LogStr::NoSay);

        ReadShared(answer, saved);
        answer.Say = ReadSpokenWords(saved[Str::Say], Str::Say);
        if (saved[Str::Reason])
            answer.Reason = ReadSpokenWords(saved[Str::Reason], Str::Reason);
        answer.Then = ReadList(saved, Str::Then);
    }

    static std::vector<DialogueAnswer> ReadAnswers(const YAML::Node& saved);
    static std::vector<std::vector<DialogueStep>> ReadOneOf(const YAML::Node& saved);

    static void ReadStep(DialogueStep& step, const YAML::Node& saved) {
        CheckWords(saved, Join(Join(s_InStep, s_OnlyInStep), s_SharedWords));
        ReadShared(step, saved);

        if (saved[Str::By])
            step.By = ReadWord(saved[Str::By], Str::By);
        if (saved[Str::Say])
            step.Say = ReadSpokenWords(saved[Str::Say], Str::Say);
        if (saved[Str::Answers])
            step.Answers = ReadAnswers(saved[Str::Answers]);
        if (saved[Str::Seconds])
            step.Seconds = ReadSeconds(saved[Str::Seconds]);

        step.Then = ReadList(saved, Str::Then);
        step.Else = ReadList(saved, Str::Else);

        if (saved[Str::Pick])
            step.Pick = ReadChoice<PickOrder>(saved[Str::Pick], Str::Pick);
        if (saved[Str::OneOf])
            step.OneOf = ReadOneOf(saved[Str::OneOf]);
    }

    // One that can't be read keeps its mistake, so that DialogueChecker finds all of them in their order
    template<typename T>
    static T ReadOrKeepMistake(const YAML::Node& saved, void (*readInto)(T& read, const YAML::Node& saved)) {
        T read;
        read.Line = GetLineInFile(saved);
        try {
            if (IsInItself(saved))
                throw MakeMistake(saved, LogStr::InItself);

            const OpenNodeScope scope(saved);
            if (!saved.IsMap() || HasOwnTag(saved))
                throw MakeMistake(saved, LogStr::NoMap);

            readInto(read, saved);
        } catch (const YAML::Exception& error) {
            read.Mistake = FileMistake { error.mark.line + 1, error.msg };
        }

        return read;
    }

    static std::vector<DialogueAnswer> ReadAnswers(const YAML::Node& saved) {
        if (!saved.IsSequence())
            throw MakeMistake(saved, LogStr::NoAnswers);

        std::vector<DialogueAnswer> answers;
        for (const YAML::Node& answer : saved)
            answers.push_back(ReadOrKeepMistake(answer, ReadAnswer));

        return answers;
    }

    // One that has only mistakes stays as an empty list, because Next counts them
    static std::vector<std::vector<DialogueStep>> ReadOneOf(const YAML::Node& saved) {
        if (!saved.IsSequence())
            throw MakeMistake(saved, LogStr::NoLists);

        std::vector<std::vector<DialogueStep>> lists;
        for (const YAML::Node& list : saved) {
            if (list.IsSequence())
                lists.push_back(ReadSteps(list));
            else
                lists.push_back({ ReadOrKeepMistake(list, ReadStep) });
        }

        return lists;
    }

    std::vector<DialogueStep> ReadSteps(const YAML::Node& saved) {
        std::vector<DialogueStep> steps;
        for (const YAML::Node& step : saved)
            steps.push_back(ReadOrKeepMistake(step, ReadStep));

        return steps;
    }
}
