#pragma once

#include <map>
#include <string>
#include <vector>

namespace Thane {
    using MarksByDialogue = std::map<std::string, std::vector<std::string>>;

    bool HasMark(const MarksByDialogue& marks, const std::string& dialogue, const std::string& mark);
    void AddMark(MarksByDialogue& marks, const std::string& dialogue, const std::string& mark);

    struct DialogueMemory {
        MarksByDialogue UsedUp;
        MarksByDialogue SaidLines;
        MarksByDialogue PickedAnswers;
    };
}
