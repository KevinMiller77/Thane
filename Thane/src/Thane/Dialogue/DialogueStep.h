#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <Asset/FileMistakes.h>
#include <Text/Text.h>

namespace Thane {
    struct UsedWord {
        std::string Word;
        int Line = 0;
    };

    struct StepOrAnswer {
        int Line = 0;
        std::vector<UsedWord> UsedWords;
        std::optional<FileMistake> Mistake;

        std::map<std::string, std::string> Notes;
    };

    struct DialogueStep : StepOrAnswer {
        std::string By;
        std::optional<Text> Say;
    };
}
