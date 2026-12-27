#pragma once

#include <map>
#include <string>
#include <vector>

namespace Thane {
    enum class TalkFrameKind { Part, Then, Else, List, Answer, Effects };

    enum class EffectsLeft { None, JumpOrVisit, Send, All };

    struct TalkPlaceLevel {
        TalkFrameKind Kind = TalkFrameKind::Part;
        std::string OtherDialogue;
        std::string Part;
        std::string Answer;
        int Number = 0;

        std::string Step;
        int SameBefore = 0;
        bool IsAgain = false;

        EffectsLeft Left = EffectsLeft::None;
    };

    struct TalkPlace {
        std::string Dialogue;
        std::vector<TalkPlaceLevel> Levels;
        std::map<std::string, std::vector<std::string>> UsedUp;

        bool IsEmpty() const { return Levels.empty(); }
    };
}
