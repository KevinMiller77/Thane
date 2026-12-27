#include "Dialogues.h"

#include <set>

#include <Storage/KnownVariables.h>
#include <Tables/Tables.h>
#include <Utils/Logging.h>

namespace Thane {
    struct Question {
        OwnedFunction<Variables::Value(const Talk& talk)> Ask;
        const void* Layer = nullptr;
    };

    static std::map<std::string, Question> s_Questions;
    static std::set<std::string> s_ReportedNames;

    // Of a script, or of the whole game
    void Dialogues::AddQuestion(const std::string& name, const OwnedFunction<Variables::Value(const Talk& talk)>& question) {
        AddQuestionOf(nullptr, name, question);
    }

    // If the script or the layer that added one is gone, its name is free again
    void Dialogues::AddQuestionOf(const void* layer, const std::string& name, const OwnedFunction<Variables::Value(const Talk& talk)>& question) {
        if (name.empty() || !question) {
            LOG_ERR("[Dialogue] The question \"%s\" needs a name and a function\n", name.c_str());
            return;
        }

        const auto known = s_Questions.find(name);
        if (known != s_Questions.end() && known->second.Ask) {
            LOG_ERR("[Dialogue] There are two questions with the name %s. The first one is used\n", name.c_str());
            return;
        }

        s_Questions[name] = { question, layer };
    }

    void Dialogues::ForgetQuestionsOf(const void* layer) {
        std::erase_if(s_Questions, [&](const auto& entry) { return entry.second.Layer == layer; });
    }

    // A variable with the same name counts everywhere
    bool Dialogues::IsQuestion(const std::string& name) {
        const auto found = s_Questions.find(name);
        return found != s_Questions.end() && found->second.Ask && !KnownVariables::IsListed(name);
    }

    // The variables have their defaults. What a question answers can't be told before it is asked.
    // Nothing if a table has mistakes, because each name that is missing in it would be a false error
    std::optional<std::map<std::string, std::optional<Variables::Value>>> Dialogues::GetKnownNames() {
        std::map<std::string, std::optional<Variables::Value>> known = KnownVariables::GetDefaults();
        if (Tables::HaveMistakes())
            return std::nullopt;

        for (const auto& [name, question] : s_Questions) {
            if (!question.Ask)
                continue;

            const bool isFree = known.insert({ name, std::nullopt }).second;
            if (!isFree && s_ReportedNames.insert(name).second)
                LOG_ERR("[Dialogue] %s is a variable, so it can't be a question too. Files use the variable\n", name.c_str());
        }

        return known;
    }

    void Dialogues::Forget() {
        s_Questions.clear();
        s_ReportedNames.clear();
    }
}
