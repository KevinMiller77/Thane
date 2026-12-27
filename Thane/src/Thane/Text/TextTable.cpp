#include "TextTable.h"

#include <algorithm>
#include <map>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Texts );
    Str( Note  );
    Str( Count );

    Str( Other );

    static constexpr size_t s_ShortestWithTwoTypos = 4;

    LogStr( NoTexts,     "Texts must be a map from IDs to their languages" );
    LogStr( NoData,      "the Data of a text table must be a map with Texts in it" );
    LogStr( NoLanguages, " needs its languages, such as { en: Continue }" );
    LogStr( NoLanguage,  " has a language that isn't a word" );
    LogStr( WrongNote,   " has a Note that isn't a text" );
    LogStr( WrongCount,  " needs the name of a value behind Count, such as Count: Laps" );
    LogStr( Misspelled,  " isn't a language" );
    LogStr( Of,          " of " );
    LogStr( NoWords,     " has no words, so it is left out. Write \"\" for an empty text, and put quotes around words with a comma and around the word Null" );
    LogStr( NoForm,      " isn't a form for a number" );
    LogStr( NoOther,     " is left out. It needs Other, the words for all numbers without a form of their own" );
    LogStr( NeedsQuotes, " is left out. Words that begin with {, [ or ! need quotes around them" );

    static bool FindForm(const std::string& name, PluralForm& form) {
        return FindByName(GetEnumNames<PluralForm>(), name, form);
    }

    static std::vector<std::string> GetFormNames() {
        std::vector<std::string> names;
        for (const auto& [form, name] : GetEnumNames<PluralForm>())
            names.push_back(name);

        return names;
    }

    // {Laps} without quotes is a map too, with a name and nothing behind it
    static bool HasForms(const YAML::Node& words) {
        return words.IsMap() && std::any_of(words.begin(), words.end(), [](const auto& entry) {
            PluralForm form;
            return !IsMissing(entry.second) || FindForm(ReadText(entry.first), form);
        });
    }

    static YAML::Node SaveWords(const Translation& translation) {
        if (translation.WordsByForm.empty())
            return YAML::Node(translation.Words);

        YAML::Node saved(YAML::NodeType::Map);
        saved.SetStyle(YAML::EmitterStyle::Flow);
        for (const auto& [form, words] : translation.WordsByForm)
            saved[GetEnumNames<PluralForm>().at(form)] = words;

        saved[Str::Other] = translation.Words;

        return saved;
    }

    static bool IsTypoOf(const std::string& key, const std::string& known) {
        const bool hasRegion = key.find('-') != std::string::npos;
        if (hasRegion)
            return false;

        const size_t typos = GetEditDistance(ToLowercase(key), ToLowercase(known));
        return key != known && typos <= (key.size() < s_ShortestWithTwoTypos ? 1 : 2);
    }

    std::string TextTable::FindSaveProblem() const {
        return m_Mistakes.DescribeSaveProblem();
    }

    void TextTable::SetTexts(const std::vector<TranslatedText>& texts) {
        m_Texts = texts;
        MarkDirty();
    }

    void TextTable::Serialize(YAML::Node& data) const {
        YAML::Node texts(YAML::NodeType::Map);
        for (const TranslatedText& text : m_Texts) {
            YAML::Node saved(YAML::NodeType::Map);
            if (!text.Note.empty())
                saved[Str::Note] = text.Note;
            if (!text.Count.empty())
                saved[Str::Count] = text.Count;

            for (const Translation& translation : text.Translations)
                saved[translation.LanguageCode] = SaveWords(translation);

            texts.force_insert(text.ID, saved);
        }

        data[Str::Texts] = texts;
    }

    // False without words for Other. A broken form is left out, and its numbers get those
    bool TextTable::LoadForms(Translation& translation, const std::string& name, const YAML::Node& where, const YAML::Node& saved) {
        std::map<PluralForm, int> linesByForm;
        for (const auto& entry : saved) {
            const std::string key = ReadText(entry.first);
            const std::string formOf = key + LogStr::Of + name;
            const YAML::Node& words = entry.second;

            PluralForm form;
            if (!FindForm(key, form))
                m_Mistakes.Log(entry.first, formOf + LogStr::NoForm + SuggestClosest(key, GetFormNames()));
            else if (linesByForm.contains(form))
                m_Mistakes.LogTwice(entry.first, formOf, linesByForm[form]);
            else if (HasOwnTag(words) || (!words.IsScalar() && !IsMissing(words)))
                m_Mistakes.Log(entry.first, formOf + LogStr::NeedsQuotes);
            else if (IsMissing(words))
                m_Mistakes.Log(entry.first, formOf + LogStr::NoWords);
            else {
                linesByForm[form] = GetLineInFile(entry.first);
                translation.WordsByForm[form] = ReadText(words);
            }
        }

        const auto other = translation.WordsByForm.find(PluralForm::Other);
        if (other == translation.WordsByForm.end()) {
            m_Mistakes.Log(where, name + LogStr::NoOther);
            return false;
        }

        translation.Words = other->second;
        translation.WordsByForm.erase(other);

        return true;
    }

    // False if the entry is left out
    bool TextTable::LoadEntry(TranslatedText& text, const std::string& key, const YAML::Node& where, const YAML::Node& words) {
        const std::string name = key + LogStr::Of + text.ID;

        std::string problem;
        if (HasOwnTag(words))
            problem = name + LogStr::NeedsQuotes;
        else if (key == Str::Count && ReadText(words).empty())
            problem = text.ID + LogStr::WrongCount;
        else if (key == Str::Note && !words.IsScalar() && !IsMissing(words))
            problem = text.ID + LogStr::WrongNote;
        else if (key != Str::Note && IsMissing(words))
            problem = name + LogStr::NoWords;
        else if (IsTypoOf(key, Str::Note) || IsTypoOf(key, Str::Count))
            problem = name + LogStr::Misspelled + SuggestClosest(key, { Str::Note, Str::Count });
        else if (key != Str::Note && !words.IsScalar() && !HasForms(words))
            problem = name + LogStr::NeedsQuotes;

        if (!problem.empty()) {
            m_Mistakes.Log(where, problem);
            return false;
        }

        if (key == Str::Note) {
            text.Note = ReadText(words);
            return true;
        }

        if (key == Str::Count) {
            text.Count = ReadText(words);
            return true;
        }

        Translation translation { key, ReadText(words) };
        if (words.IsMap() && !LoadForms(translation, name, where, words))
            return false;

        text.Translations.push_back(translation);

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
                m_Mistakes.Log(entry.first, text.ID + LogStr::NoLanguage);
            else if (first != linesByKey.end())
                m_Mistakes.LogTwice(entry.first, key + LogStr::Of + text.ID, first->second);
            else if (LoadEntry(text, key, entry.first, entry.second)) {
                linesByKey[ToLowercase(key)] = GetLineInFile(entry.first);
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

        const YAML::Node texts = FindFirstWithValue(data, Str::Texts);
        if (!IsMissing(texts) && !texts.IsMap())
            throw YAML::RepresentationException(texts.Mark(), LogStr::NoTexts);

        m_Mistakes.LogWrongKeys(data, { Str::Texts });

        std::map<std::string, int> linesByID;
        std::map<std::string, size_t> placesByID;
        for (const auto& entry : texts) {
            const std::string id = ReadText(entry.first);
            const auto first = linesByID.find(id);

            if (id.empty())
                m_Mistakes.LogNoID(entry.first);
            else if (first != linesByID.end())
                m_Mistakes.LogTwice(entry.first, id, first->second);
            else if (!entry.second.IsMap())
                m_Mistakes.Log(entry.first, id + LogStr::NoLanguages);
            else {
                TranslatedText text;
                text.ID = id;
                if (LoadText(text, entry.second))
                    linesByID[id] = GetLineInFile(entry.first);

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
