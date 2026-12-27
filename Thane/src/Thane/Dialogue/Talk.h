#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Dialogue/DialogueEnums.h>
#include <Dialogue/TalkPlace.h>
#include <Scene/Entity.h>
#include <Storage/Variables.h>
#include <Text/Text.h>

namespace Thane {
    class RunningTalk;

    struct TalkOptions {
        std::map<std::string, Entity> Speakers;
        TalkPlace At;

        std::function<void()> OnDone;
        bool UsesAppTime = false;
        TalkSkip WhenSkipped = TalkSkip::ToAnswers;
    };

    struct TalkLine {
        Text Words;

        std::string Speaker;
        Entity SpeakerEntity;

        std::map<std::string, std::string> Notes;
        bool WasSeen = false;
    };

    struct TalkAnswer {
        Text Words;

        bool CanBePicked = true;
        Text Reason;

        std::map<std::string, std::string> Notes;
        bool WasPicked = false;
    };

    class Talk {
    public:
        Talk() = default;

        bool NextLine() const;
        bool Pick(int number) const;
        bool Skip() const;
        void Stop() const;

        bool IsRunning() const;
        TalkLine GetLine() const;
        std::vector<TalkAnswer> GetAnswers() const;
        float GetSecondsLeft() const;
        TalkPlace GetPlace() const;
        std::map<std::string, std::string> GetNotes() const;

        bool operator==(const Talk& other) const = default;

    THANE_INTERNAL:
        explicit Talk(const Ref<RunningTalk>& running) : m_Running(running) {}

        bool EndWaitOfMessage(int number) const;
        void StopWithNextUpdate() const;

    private:
        Ref<RunningTalk> m_Running;
    };

    struct DialogueStarted {
        Thane::Talk Talk;
    };

    struct DialogueSaid {
        Thane::Talk Talk;
        TalkLine Line;
        std::vector<TalkAnswer> Answers;
    };

    class DialogueSent {
    public:
        bool Is(const std::string& name) const;
        bool Done() const;

        Thane::Talk Talk;
        Variables Values;
        bool IsSkipping = false;

    THANE_INTERNAL:
        DialogueSent(const Thane::Talk& talk, int number, const std::string& name, const Variables& values, bool isSkipping)
            : Talk(talk), Values(values), IsSkipping(isSkipping), m_Number(number), m_Name(name) {}

        bool WasAskedFor() const { return m_WasAskedFor; }

    private:
        int m_Number;
        std::string m_Name;
        mutable bool m_WasAskedFor = false;
    };

    struct DialogueEnded {
        Thane::Talk Talk;
        bool WasStopped = false;
    };
}
