#pragma once

#include <map>
#include <optional>
#include <string>

#include <Core/ThaneInternal.h>
#include <Dialogue/Talk.h>
#include <Scene/OwnedFunction.h>
#include <Storage/Variables.h>

namespace Thane {
    class Dialogue;
    struct TalkOwner;

    class Dialogues {
    public:
        static void AddQuestion(const std::string& name, const OwnedFunction<Variables::Value(const Talk& talk)>& question);

    THANE_INTERNAL:
        static void AddQuestionOf(const void* layer, const std::string& name, const OwnedFunction<Variables::Value(const Talk& talk)>& question);
        static void ForgetQuestionsOf(const void* layer);

        static bool IsQuestion(const std::string& name);
        static std::optional<Variables::Value> FindAnswer(const std::string& name, const Talk& talk);
        static std::optional<std::map<std::string, std::optional<Variables::Value>>> GetKnownNames();

        static Talk Start(const Ref<Dialogue>& dialogue, const TalkOwner& owner, const TalkOptions& options);
        static Talk Start(const Ref<Dialogue>& dialogue, const TalkOwner& owner, const TalkOptions& options, const OwnedFunction<void()>& onDone);

        static void Update(float appSeconds);
        static void NoteOwnerGone(const void* owner);
        static void ForgetEntitiesOf(const Scene& scene);

        static void Shutdown();
    };
}
