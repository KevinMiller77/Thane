#pragma once

#include <map>
#include <string>
#include <vector>

#include <Text/Text.h>

namespace Thane {
    enum class TalkFrameKind { Part, Then, Else, List, Answer, Effects };

    enum class EffectsLeft { None, End, JumpOrVisit, Send, All };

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

    struct KeptLine {
        Text Words;
        std::string Speaker;

        std::map<std::string, std::string> Notes;
        bool WasSeen = false;
    };

    struct TalkPlaceFields {
        std::string Dialogue;
        KeptLine Line;

        std::vector<TalkPlaceLevel> Levels;
        std::map<std::string, std::vector<std::string>> UsedUp;
    };
}
