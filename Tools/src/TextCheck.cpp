#include "TextCheck.h"

#include <algorithm>
#include <string>

#include <Asset/FileMistakes.h>
#include <Text/TextTable.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "ProjectTexts.h"

namespace Thane {
    // Words beside an ID only count where they stand. So another place with the ID alone needs a table
    static void CheckIDs(const std::vector<FoundText>& texts, const std::vector<std::string>& ids) {
        for (const FoundText& text : texts) {
            const bool isMissing = !text.ID.empty() && text.Words.empty() && std::find(ids.begin(), ids.end(), text.ID) == ids.end();
            if (isMissing)
                LOG_ERR("[Check] %s, line %d: no text table has the ID %s%s\n", text.Path.c_str(), GetLineInFile(text.Saved), text.ID.c_str(), SuggestClosest(text.ID, ids).c_str());
        }
    }

    // A table that can't be read as a whole is told already, and then nobody knows which IDs it has
    void CheckTexts(const std::vector<AssetEntry>& assets, const std::filesystem::path& folder) {
        const ProjectTexts project = LoadProjectTexts(assets, folder);
        if (!project.UnreadTables.empty())
            return;

        std::vector<std::string> ids;
        for (const LoadedTextTable& table : project.Tables) {
            for (const TranslatedText& text : table.Table->GetTexts())
                ids.push_back(text.ID);
        }

        CheckIDs(project.Found, ids);
    }
}
