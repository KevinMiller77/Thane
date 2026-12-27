#pragma once

#include <functional>
#include <map>
#include <string>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Scene/Entity.h>
#include <Text/Text.h>

namespace Thane {
    class RunningTalk;

    struct TalkOptions {
        std::map<std::string, Entity> Speakers;

        std::function<void()> OnDone;
    };

    struct TalkLine {
        Text Words;

        std::string Speaker;
        Entity SpeakerEntity;

        std::map<std::string, std::string> Notes;
    };

    class Talk {
    public:
        Talk() = default;

        bool NextLine() const;
        void Stop() const;

        bool IsRunning() const;
        TalkLine GetLine() const;
        std::map<std::string, std::string> GetNotes() const;

        bool operator==(const Talk& other) const = default;

    THANE_INTERNAL:
        explicit Talk(const Ref<RunningTalk>& running) : m_Running(running) {}

    private:
        Ref<RunningTalk> m_Running;
    };

    struct DialogueStarted {
        Thane::Talk Talk;
    };

    struct DialogueSaid {
        Thane::Talk Talk;
        TalkLine Line;
    };

    struct DialogueEnded {
        Thane::Talk Talk;
        bool WasStopped = false;
    };
}
