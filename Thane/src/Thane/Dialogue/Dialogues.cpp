#include "Dialogues.h"

#include <algorithm>
#include <set>
#include <vector>

#include <Asset/AssetManager.h>
#include <Dialogue/Dialogue.h>
#include <Storage/KnownVariables.h>
#include <Tables/Tables.h>
#include <Utils/Logging.h>

#include "DialogueWords.h"
#include "RunningTalk.h"

namespace Thane {
    struct Question {
        OwnedFunction<Variables::Value(const Talk& talk)> Ask;
        const void* Layer = nullptr;
    };

    static std::map<std::string, Question> s_Questions;
    static std::set<std::string> s_ReportedNames;

    static std::vector<Ref<RunningTalk>> s_Talks;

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

    // Nothing if there is no such question. Kept while it runs, because it can take the questions away
    std::optional<Variables::Value> Dialogues::FindAnswer(const std::string& name, const Talk& talk) {
        if (!IsQuestion(name))
            return std::nullopt;

        const OwnedFunction<Variables::Value(const Talk& talk)> question = s_Questions.at(name).Ask;
        return question(talk);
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

    Talk Dialogues::Start(const Ref<Dialogue>& dialogue, const TalkOwner& owner, const TalkOptions& options) {
        return Start(dialogue, owner, options, options.OnDone);
    }

    // A game can hold one whose file was changed and read again since
    static Ref<Dialogue> GetCurrent(const Ref<Dialogue>& dialogue) {
        return AssetManager::HasFile(*dialogue) ? AssetManager::Load<Dialogue>(dialogue->GetID()) : dialogue;
    }

    // The first line comes with the next update, so whoever starts it has its Talk by then
    Talk Dialogues::Start(const Ref<Dialogue>& dialogue, const TalkOwner& owner, const TalkOptions& options, const OwnedFunction<void()>& onDone) {
        if (!dialogue) {
            LOG_ERR("[Dialogue] Can't start a dialogue that is null\n");
            return {};
        }

        const Ref<Dialogue> current = GetCurrent(dialogue);
        const std::deque<Dialogue::Part>& parts = current->GetParts();
        const bool hasStart = std::any_of(parts.begin(), parts.end(), [](const Dialogue::Part& part) { return part.Name == Str::Start; });
        if (!hasStart) {
            if (!current->CouldNotBeLoaded())
                LOG_ERR("[Dialogue] %s has no part %s, so it doesn't start\n", current->GetCodeNameOrID().c_str(), Str::Start);

            return {};
        }

        const Ref<RunningTalk> talk = CreateRef<RunningTalk>(*current, owner, options, onDone);
        s_Talks.push_back(talk);

        return Talk(talk);
    }

    // One that a listener starts comes in the next frame, or two that start each other would never end
    void Dialogues::Update(float appSeconds) {
        const std::vector<Ref<RunningTalk>> talks = s_Talks;
        for (const Ref<RunningTalk>& talk : talks)
            talk->Update(appSeconds);

        std::erase_if(s_Talks, [](const Ref<RunningTalk>& talk) { return talk->HasEnded(); });
    }

    void Dialogues::NoteOwnerGone(const void* owner) {
        for (const Ref<RunningTalk>& talk : s_Talks)
            talk->NoteOwnerGone(owner);
    }

    void Dialogues::ForgetEntitiesOf(const Scene& scene) {
        for (const Ref<RunningTalk>& talk : s_Talks)
            talk->ForgetEntitiesOf(scene);
    }

    // A game can still hold a Talk
    void Dialogues::Shutdown() {
        for (const Ref<RunningTalk>& talk : s_Talks)
            talk->Forget();

        s_Talks.clear();
        s_Questions.clear();
        s_ReportedNames.clear();
    }
}
