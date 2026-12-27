#include "DialogueReader.h"

#include <algorithm>
#include <set>

#include <Asset/FileMistakes.h>
#include <Storage/VariablesYAML.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

#include "DialogueWords.h"

namespace Thane {
    static const std::vector<std::string> s_StepWords = { Str::By, Str::Say, Str::Set, Str::Add, Str::Send, Str::Values, Str::Waits, Str::Notes };
    static const std::vector<std::string> s_TextWords = { Str::ID, Str::Text, Str::Values };

    LogStr( NoMap,       "it isn't a map such as { Say: Hello }" );
    LogStr( UnknownWord, " isn't known in it" );
    LogStr( NoComma,     " isn't known in it. Words with a comma in them need quotes around them" );
    LogStr( Twice,       " is in it twice" );
    LogStr( NoValue,     " has no value" );
    LogStr( NoQuotes,    " needs quotes around words that begin with ! or {" );
    LogStr( NoWord,      " needs a word" );
    LogStr( TrueOrFalse, " is true or false" );
    LogStr( NoEffects,   " needs names and values, such as { Gold: 20 }" );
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

    static std::string ReadWord(const YAML::Node& saved, const std::string& word) {
        const std::string text = ReadText(saved);
        if (text.empty())
            throw MakeMistake(saved, word + LogStr::NoWord);

        return text;
    }

    // For YAML, {Gold} without quotes is a map in which Gold has no value
    static Text ReadSpokenWords(const YAML::Node& saved, const std::string& word) {
        const bool isNameInBraces = saved.IsMap() && saved.size() == 1 && IsMissing(saved.begin()->second);
        if (isNameInBraces && ReadText(saved.begin()->first) != Str::ID)
            throw MakeMistake(saved, word + LogStr::NoQuotes);
        if (saved.IsMap())
            CheckWords(saved, s_TextWords);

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

        const YAML::Node waits = saved[Str::Waits];
        const bool isTrueOrFalse = waits && waits.IsScalar() && YAML::convert<bool>::decode(waits, message.Waits);
        if (waits && !isTrueOrFalse)
            throw MakeMistake(waits, std::string(Str::Waits) + LogStr::TrueOrFalse);

        return message;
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

        if (saved[Str::Set])
            read.Set = ReadEffects(saved[Str::Set], Str::Set);
        if (saved[Str::Add])
            read.Add = ReadEffects(saved[Str::Add], Str::Add);
        if (saved[Str::Send])
            read.Send = ReadMessage(saved);
        if (saved[Str::Notes])
            read.Notes = ReadNotes(saved[Str::Notes]);
    }

    static void ReadStep(DialogueStep& step, const YAML::Node& saved) {
        CheckWords(saved, s_StepWords);
        ReadShared(step, saved);

        if (saved[Str::By])
            step.By = ReadWord(saved[Str::By], Str::By);
        if (saved[Str::Say])
            step.Say = ReadSpokenWords(saved[Str::Say], Str::Say);
    }

    // One that can't be read keeps its mistake, so that DialogueChecker finds all of them in their order
    template<typename T>
    static T ReadOrKeepMistake(const YAML::Node& saved, void (*readInto)(T& read, const YAML::Node& saved)) {
        T read;
        read.Line = GetLineInFile(saved);
        try {
            if (!saved.IsMap() || HasOwnTag(saved))
                throw MakeMistake(saved, LogStr::NoMap);

            readInto(read, saved);
        } catch (const YAML::Exception& error) {
            read.Mistake = FileMistake { error.mark.line + 1, error.msg };
        }

        return read;
    }

    std::vector<DialogueStep> ReadSteps(const YAML::Node& saved) {
        std::vector<DialogueStep> steps;
        for (const YAML::Node& step : saved)
            steps.push_back(ReadOrKeepMistake(step, ReadStep));

        return steps;
    }
}
