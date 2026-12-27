#include "TextTable.h"

#include <algorithm>
#include <iterator>
#include <map>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Texts );
    Str( Note  );
    Str( Count );

    Str( Zero  );
    Str( One   );
    Str( Two   );
    Str( Few   );
    Str( Many  );
    Str( Other );

    static constexpr const char* s_Forms[] = { Str::Zero, Str::One, Str::Two, Str::Few, Str::Many, Str::Other };

    static constexpr size_t s_ShortestWithTwoTypos = 4;

    LogStr( NoTexts,       "Texts must be a map from IDs to their languages" );
    LogStr( NoData,        "the Data of a text table must be a map with Texts in it" );
    LogStr( UnknownInData, " isn't known in a text table. Did you mean " );
    LogStr( NoID,          "an ID is a word. The word Null needs quotes around it" );
    LogStr( NoLanguages,   " needs its languages, such as { en: Continue }" );
    LogStr( NoLanguage,    " has a language that isn't a word" );
    LogStr( WrongNote,     " has a Note that isn't a text" );
    LogStr( NoCountYet,    " has a Count. Words that depend on a number can't be used yet, so it is left out" );
    LogStr( Misspelled,    " isn't a language. Did you mean " );
    LogStr( OnLine,        ", line " );
    LogStr( Of,            " of " );
    LogStr( Twice,         " is there twice. The first one is used, in line " );
    LogStr( NoWords,       " has no words, so it is left out. Write \"\" for an empty text, and put quotes around words with a comma and around the word Null" );
    LogStr( NoFormsYet,    " has several forms. Words that depend on a number can't be used yet, so this language is left out" );
    LogStr( NeedsQuotes,   " is left out. Words that begin with {, [ or ! need quotes around them" );
    LogStr( WouldBeLost,   "it was loaded with mistakes, and what was left out would be lost. Correct them first: " );

    static int GetLine(const YAML::Node& node) {
        return node.Mark().line + 1;
    }

    static bool HasForms(const YAML::Node& words) {
        return words.IsMap() && std::any_of(std::begin(s_Forms), std::end(s_Forms), [&](const char* form) { return words[form].IsDefined(); });
    }

    // !Go left is a tag and the word left for YAML
    static bool HasOwnTag(const YAML::Node& words) {
        const std::string& tag = words.Tag();
        return !tag.empty() && tag != YAMLTags::Plain && !IsMarkedAsText(words);
    }

    static bool IsTypoOf(const std::string& key, const std::string& known) {
        const bool hasRegion = key.find('-') != std::string::npos;
        if (hasRegion)
            return false;

        const size_t typos = GetEditDistance(ToLowercase(key), ToLowercase(known));
        return key != known && typos <= (key.size() < s_ShortestWithTwoTypos ? 1 : 2);
    }

    // An empty Texts doesn't hide one with texts below it
    static YAML::Node FindFirstTexts(const YAML::Node& data) {
        for (const auto& entry : data) {
            if (ReadText(entry.first) == Str::Texts && !IsMissing(entry.second))
                return entry.second;
        }

        return YAML::Node();
    }

    void TextTable::LogProblem(const YAML::Node& where, const std::string& problem) {
        const std::string described = GetFilePath().u8string() + LogStr::OnLine + std::to_string(GetLine(where)) + ": " + problem;
        LOG_ERR("[Text] %s\n", described.c_str());

        if (m_FirstProblem.empty())
            m_FirstProblem = described;
    }

    std::string TextTable::FindSaveProblem() const {
        return m_FirstProblem.empty() ? "" : LogStr::WouldBeLost + m_FirstProblem;
    }

    void TextTable::Serialize(YAML::Node& data) const {
        YAML::Node texts(YAML::NodeType::Map);
        for (const TranslatedText& text : m_Texts) {
            YAML::Node saved(YAML::NodeType::Map);
            if (!text.Note.empty())
                saved[Str::Note] = text.Note;

            for (const Translation& translation : text.Translations)
                saved[translation.LanguageCode] = translation.Words;

            texts.force_insert(text.ID, saved);
        }

        data[Str::Texts] = texts;
    }

    // False if the entry is left out
    bool TextTable::LoadEntry(TranslatedText& text, const std::string& key, const YAML::Node& where, const YAML::Node& words) {
        const std::string name = key + LogStr::Of + text.ID;

        std::string problem;
        if (HasOwnTag(words))
            problem = name + LogStr::NeedsQuotes;
        else if (key == Str::Count)
            problem = text.ID + LogStr::NoCountYet;
        else if (key == Str::Note && !words.IsScalar() && !IsMissing(words))
            problem = text.ID + LogStr::WrongNote;
        else if (key != Str::Note && IsMissing(words))
            problem = name + LogStr::NoWords;
        else if (IsTypoOf(key, Str::Note) || IsTypoOf(key, Str::Count))
            problem = name + LogStr::Misspelled + (IsTypoOf(key, Str::Note) ? Str::Note : Str::Count) + "?";
        else if (HasForms(words))
            problem = name + LogStr::NoFormsYet;
        else if (key != Str::Note && !words.IsScalar())
            problem = name + LogStr::NeedsQuotes;

        if (!problem.empty()) {
            LogProblem(where, problem);
            return false;
        }

        if (key == Str::Note)
            text.Note = ReadText(words);
        else
            text.Translations.push_back({ key, ReadText(words) });

        return true;
    }

    // False if mistakes left it without words
    bool TextTable::LoadText(TranslatedText& text, const YAML::Node& saved) {
        bool hasMistakes = false;
        std::map<std::string, int> linesByKey;
        for (const auto& entry : saved) {
            const std::string key = ReadText(entry.first);
            const auto first = linesByKey.find(ToLowercase(key));

            if (key.empty())
                LogProblem(entry.first, text.ID + LogStr::NoLanguage);
            else if (first != linesByKey.end())
                LogProblem(entry.first, key + LogStr::Of + text.ID + LogStr::Twice + std::to_string(first->second));
            else if (LoadEntry(text, key, entry.first, entry.second)) {
                linesByKey[ToLowercase(key)] = GetLine(entry.first);
                continue;
            }

            hasMistakes = true;
        }

        return !hasMistakes || !text.Translations.empty();
    }

    bool TextTable::Deserialize(const YAML::Node& data, uint32_t version) {
        if (IsMissing(data))
            return true;
        if (!data.IsMap())
            throw YAML::RepresentationException(data.Mark(), LogStr::NoData);

        const YAML::Node texts = FindFirstTexts(data);
        if (!IsMissing(texts) && !texts.IsMap())
            throw YAML::RepresentationException(texts.Mark(), LogStr::NoTexts);

        int lineOfTexts = 0;
        for (const auto& entry : data) {
            const std::string key = ReadText(entry.first);
            if (key != Str::Texts)
                LogProblem(entry.first, key + LogStr::UnknownInData + Str::Texts + "?");
            else if (lineOfTexts > 0)
                LogProblem(entry.first, key + LogStr::Twice + std::to_string(lineOfTexts));
            else if (!IsMissing(entry.second))
                lineOfTexts = GetLine(entry.first);
        }

        std::map<std::string, int> linesByID;
        std::map<std::string, size_t> placesByID;
        for (const auto& entry : texts) {
            const std::string id = ReadText(entry.first);
            const auto first = linesByID.find(id);

            if (id.empty())
                LogProblem(entry.first, LogStr::NoID);
            else if (first != linesByID.end())
                LogProblem(entry.first, id + LogStr::Twice + std::to_string(first->second));
            else if (!entry.second.IsMap())
                LogProblem(entry.first, id + LogStr::NoLanguages);
            else {
                TranslatedText text;
                text.ID = id;
                if (LoadText(text, entry.second))
                    linesByID[id] = GetLine(entry.first);

                const auto [place, isNew] = placesByID.insert({ id, m_Texts.size() });
                if (isNew)
                    m_Texts.push_back(text);
                else
                    m_Texts[place->second] = text;
            }
        }

        return true;
    }
}
