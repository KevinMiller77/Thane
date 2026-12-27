#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <Asset/FileMistakes.h>
#include <Storage/Variables.h>
#include <Text/Text.h>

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

    struct StepOrAnswer {
        int Line = 0;
        std::vector<UsedWord> UsedWords;
        std::optional<FileMistake> Mistake;

        std::vector<VariableEffect> Set;
        std::vector<VariableEffect> Add;
        std::optional<DialogueMessage> Send;

        std::map<std::string, std::string> Notes;
    };

    struct DialogueStep : StepOrAnswer {
        std::string By;
        std::optional<Text> Say;
    };
}
