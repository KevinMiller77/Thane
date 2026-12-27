#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <Asset/FileMistakes.h>
#include <Dialogue/DialogueEnums.h>
#include <Storage/Conditions.h>
#include <Storage/Variables.h>
#include <Text/Text.h>
#include <Utils/GUID.h>

namespace Thane {
    struct UsedWord {
        std::string Word;
        int Line = 0;
    };

    struct VariableEffect {
        std::string Name;
        Variables::Value Value;

        int Line = 0;
    };

    struct DialogueMessage {
        std::string Name;
        Variables Values;

        bool Waits = false;
    };

    struct DialogueTarget {
        GUID Dialogue;
        std::string Part;
    };

    struct StepOrAnswer {
        int Line = 0;
        std::vector<UsedWord> UsedWords;
        std::optional<FileMistake> Mistake;

        std::string Name;

        Conditions If;
        std::optional<Thane::Once> Once;

        std::vector<VariableEffect> Set;
        std::vector<VariableEffect> Add;
        std::optional<DialogueMessage> Send;
        std::optional<DialogueTarget> JumpTo;
        std::optional<DialogueTarget> Visit;

        std::map<std::string, std::string> Notes;
    };

    struct DialogueStep;

    struct DialogueAnswer : StepOrAnswer {
        Text Say;
        std::optional<Text> Reason;

        std::vector<DialogueStep> Then;
    };

    struct DialogueStep : StepOrAnswer {
        std::string By;
        std::optional<Text> Say;

        std::vector<DialogueAnswer> Answers;
        std::optional<float> Seconds;

        std::vector<DialogueStep> Then;
        std::vector<DialogueStep> Else;

        std::vector<std::vector<DialogueStep>> OneOf;
        PickOrder Pick = PickOrder::Random;

        bool Ends = false;
    };
}
