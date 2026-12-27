#include "TextCheck.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>

#include <Asset/FileMistakes.h>
#include <Core/ThaneCommon.h>
#include <Text/Text.h>
#include <Text/TextTable.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "ProjectTexts.h"

namespace Thane {
    Str( en );

    using NamesByLanguage = std::map<std::string, std::set<std::string>>;

    struct KnownText {
        std::string ID;
        std::string Path;
        NamesByLanguage Names;

        bool IsUsed = false;
    };

    // In the order they are found, so what is listed stands together as in the files
    class KnownTexts {
    public:
        KnownText* Find(const std::string& id) {
            const auto place = m_PlacesByID.find(id);
            return place != m_PlacesByID.end() ? &m_Texts[place->second] : nullptr;
        }

        KnownText& Add(const std::string& id, const std::string& path) {
            m_PlacesByID[id] = m_Texts.size();
            return m_Texts.emplace_back(KnownText { id, path });
        }

        const std::vector<KnownText>& GetAll() const { return m_Texts; }

    private:
        std::vector<KnownText> m_Texts;
        std::map<std::string, size_t> m_PlacesByID;
    };

    static std::vector<std::string> GetCodes(const std::vector<Language>& languages) {
        std::vector<std::string> codes;
        for (const Language& language : languages)
            codes.push_back(language.Code);

        return codes.empty() ? std::vector<std::string> { Str::en } : codes;
    }

    static void AddNames(const std::string& words, std::set<std::string>& names) {
        for (const NameInText& found : Text(words).FindNamesWithoutValue())
            names.insert(found.Name);
    }

    static void AddTable(const TextTable& table, const std::string& path, const std::vector<std::string>& codes, KnownTexts& known) {
        std::set<std::string> unknownCodes;
        for (const TranslatedText& text : table.GetTexts()) {
            if (const KnownText* first = known.Find(text.ID)) {
                LOG_ERR("[Check] %s is in %s and again in %s. The first one is used\n", text.ID.c_str(), first->Path.c_str(), path.c_str());
                continue;
            }

            KnownText& added = known.Add(text.ID, path);
            for (const Translation& translation : text.Translations) {
                const auto code = std::find_if(codes.begin(), codes.end(), [&](const std::string& other) { return ToLowercase(other) == ToLowercase(translation.LanguageCode); });
                if (code == codes.end()) {
                    if (unknownCodes.insert(translation.LanguageCode).second)
                        LOG_WRN("[Check] %s has words in %s, which isn't a language of the project. Did you mean %s?\n", path.c_str(), translation.LanguageCode.c_str(), FindClosest(translation.LanguageCode, codes).c_str());
                    continue;
                }

                std::set<std::string>& names = added.Names[*code];
                AddNames(translation.Words, names);
                for (const auto& [form, words] : translation.WordsByForm)
                    AddNames(words, names);
            }
        }
    }

    // The words beside an ID are those of the main language
    static void AddWordsBesideIDs(const std::vector<FoundText>& texts, const std::string& mainCode, KnownTexts& known) {
        std::map<std::string, const FoundText*> firstByID;
        for (const FoundText& text : texts) {
            if (text.ID.empty() || text.Words.empty())
                continue;

            const auto [first, isNew] = firstByID.insert({ text.ID, &text });
            if (!isNew) {
                const FoundText& other = *first->second;
                if (other.Words != text.Words)
                    LOG_ERR("[Check] Two texts have the ID %s and different words: \"%s\" in %s, line %d, and \"%s\" in %s, line %d\n", text.ID.c_str(), other.Words.c_str(), other.Path.c_str(), GetLineInFile(other.Saved), text.Words.c_str(), text.Path.c_str(), GetLineInFile(text.Saved));
                continue;
            }

            KnownText* inTable = known.Find(text.ID);
            if (inTable && inTable->Names.contains(mainCode))
                LOG_WRN("[Check] %s, line %d: %s has words in %s beside its ID and also in %s. Those beside the ID are used\n", text.Path.c_str(), GetLineInFile(text.Saved), text.ID.c_str(), mainCode.c_str(), inTable->Path.c_str());

            std::set<std::string>& names = (inTable ? *inTable : known.Add(text.ID, text.Path)).Names[mainCode];
            names.clear();
            AddNames(text.Words, names);
        }
    }

    static void NoteUsed(const ProjectTexts& project, KnownTexts& known) {
        std::set<std::string> ids = project.IDsInFields;
        for (const FoundText& text : project.Found)
            ids.insert(text.ID);

        for (const std::string& id : ids) {
            if (KnownText* used = known.Find(id))
                used->IsUsed = true;
        }
    }

    // Before the words beside IDs are known, because those only count where they stand
    static void CheckIDs(const std::vector<FoundText>& texts, KnownTexts& inTables) {
        std::vector<std::string> ids;
        for (const KnownText& text : inTables.GetAll())
            ids.push_back(text.ID);

        for (const FoundText& text : texts) {
            const bool isMissing = !text.ID.empty() && text.Words.empty() && !inTables.Find(text.ID);
            if (isMissing)
                LOG_ERR("[Check] %s, line %d: no text table has the ID %s%s\n", text.Path.c_str(), GetLineInFile(text.Saved), text.ID.c_str(), SuggestClosest(text.ID, ids).c_str());
        }
    }

    static std::string JoinWithCommas(const std::vector<std::string>& ids) {
        std::string joined;
        for (const std::string& id : ids)
            joined += (joined.empty() ? "" : ", ") + id;

        return joined;
    }

    // Without words in the main language, and used nowhere, it is left of a line that is gone. But the game's code can still use it
    static void CheckLanguages(const std::vector<KnownText>& texts, const std::vector<std::string>& codes) {
        const std::string& mainCode = codes.front();
        for (const std::string& code : codes) {
            std::vector<std::string> missing, unused;
            for (const KnownText& text : texts) {
                if (!text.Names.contains(code))
                    (code == mainCode && !text.IsUsed ? unused : missing).push_back(text.ID);
            }

            if (!missing.empty() && code == mainCode)
                LOG_ERR("[Check] Texts without words in %s, the main language: %zu. They are %s\n", code.c_str(), missing.size(), JoinWithCommas(missing).c_str());
            else if (!missing.empty())
                LOG_WRN("[Check] Texts without words in %s: %zu. They are %s\n", code.c_str(), missing.size(), JoinWithCommas(missing).c_str());

            if (!unused.empty())
                LOG_WRN("[Check] Texts that no scene, dialogue or row uses any more, without words in %s: %zu. They are %s. They can stay, so that no new line gets their ID\n", code.c_str(), unused.size(), JoinWithCommas(unused).c_str());
        }
    }

    static void CompareNames(const KnownText& text, const std::string& has, const std::string& lacks) {
        for (const std::string& name : text.Names.at(has)) {
            if (!text.Names.at(lacks).contains(name))
                LOG_WRN("[Check] %s in %s has {%s} in %s, but not in %s\n", text.ID.c_str(), text.Path.c_str(), name.c_str(), has.c_str(), lacks.c_str());
        }
    }

    static void CheckValues(const std::vector<KnownText>& texts, const std::string& mainCode) {
        for (const KnownText& text : texts) {
            for (const auto& [code, names] : text.Names) {
                if (code == mainCode || !text.Names.contains(mainCode))
                    continue;

                CompareNames(text, mainCode, code);
                CompareNames(text, code, mainCode);
            }
        }
    }

    // A table that can't be read as a whole is told already, and then nobody knows which texts it has
    void CheckTexts(const std::vector<Language>& languages, const std::vector<AssetEntry>& assets, const std::filesystem::path& folder) {
        const ProjectTexts project = LoadProjectTexts(assets, folder);
        const std::vector<std::string> codes = GetCodes(languages);
        KnownTexts known;
        for (const LoadedTextTable& table : project.Tables)
            AddTable(*table.Table, table.Path, codes, known);

        const bool areTablesRead = project.UnreadTables.empty();
        if (areTablesRead)
            CheckIDs(project.Found, known);

        AddWordsBesideIDs(project.Found, codes.front(), known);
        NoteUsed(project, known);
        if (areTablesRead)
            CheckLanguages(known.GetAll(), codes);
        CheckValues(known.GetAll(), codes.front());
    }
}
