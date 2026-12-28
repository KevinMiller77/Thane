#include "FileMistakes.h"

#include <algorithm>
#include <map>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    LogStr( OnLine,      ", line " );
    LogStr( NoID,        "an ID is a word. The word Null needs quotes around it" );
    LogStr( Twice,       " is there twice. The first one is used, in line " );
    LogStr( UnknownKey,  " isn't known in a " );
    LogStr( WouldBeLost, "it was loaded with mistakes, and what was left out would be lost. Correct them first: " );

    int GetLineInFile(const YAML::Node& node) {
        return node.Mark().line + 1;
    }

    // An empty one doesn't hide another one with the same key below it. Null if there is none
    YAML::Node FindFirstWithValue(const YAML::Node& data, const std::string& key) {
        for (const auto& entry : data) {
            if (ReadText(entry.first) == key && !IsMissing(entry.second))
                return entry.second;
        }

        return YAML::Node();
    }

    void FileMistakes::Log(const YAML::Node& where, const std::string& problem) {
        Log({ GetLineInFile(where), problem });
    }

    void FileMistakes::Log(const FileMistake& mistake) {
        LogButKeep(mistake);
        Remember(mistake);
    }

    // For one that is in the log already
    void FileMistakes::Remember(const FileMistake& mistake) {
        if (m_First.empty())
            m_First = Describe(mistake);
    }

    // Nothing was left out, such as with a name that nobody has, so the file can still be saved
    void FileMistakes::LogButKeep(const FileMistake& mistake) {
        LOG_ERR("[Asset] %s\n", Describe(mistake).c_str());
    }

    std::string FileMistakes::Describe(const FileMistake& mistake) const {
        return m_Owner.GetFilePath().u8string() + LogStr::OnLine + std::to_string(mistake.Line) + ": " + mistake.Problem;
    }

    void FileMistakes::LogNoID(const YAML::Node& where) {
        Log(where, LogStr::NoID);
    }

    void FileMistakes::LogTwice(const YAML::Node& where, const std::string& name, int firstLine) {
        Log(where, name + LogStr::Twice + std::to_string(firstLine));
    }

    // A key that is there already is no typo of another one
    void FileMistakes::LogUnknownKey(const YAML::Node& key, const YAML::Node& data, const std::vector<std::string>& known) {
        std::vector<std::string> missing;
        for (const std::string& name : known) {
            if (IsMissing(FindFirstWithValue(data, name)))
                missing.push_back(name);
        }

        const std::string name = ReadText(key);
        Log(key, name + LogStr::UnknownKey + m_Owner.GetTypeName() + SuggestClosest(name, missing));
    }

    // Unknown ones and those that are there twice. True if there is an unknown one. An empty one doesn't count
    bool FileMistakes::LogWrongKeys(const YAML::Node& data, const std::vector<std::string>& known) {
        bool hasUnknownKey = false;
        std::map<std::string, int> linesByKey;
        for (const auto& entry : data) {
            const std::string key = ReadText(entry.first);
            const auto first = linesByKey.find(key);

            if (std::find(known.begin(), known.end(), key) == known.end()) {
                hasUnknownKey = true;
                LogUnknownKey(entry.first, data, known);
            } else if (first != linesByKey.end()) {
                LogTwice(entry.first, key, first->second);
            } else if (!IsMissing(entry.second)) {
                linesByKey[key] = GetLineInFile(entry.first);
            }
        }

        return hasUnknownKey;
    }

    // Empty if there was no mistake
    std::string FileMistakes::DescribeSaveProblem() const {
        return m_First.empty() ? "" : LogStr::WouldBeLost + m_First;
    }
}
