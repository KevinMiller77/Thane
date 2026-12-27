#pragma once

#include <map>
#include <string>
#include <vector>

#include <Dialogue/DialogueEnums.h>

namespace Thane {
    using MarksByDialogue = std::map<std::string, std::vector<std::string>>;

    bool HasMark(const MarksByDialogue& marks, const std::string& dialogue, const std::string& mark);
    void AddMark(MarksByDialogue& marks, const std::string& dialogue, const std::string& mark);

    struct DialogueMemory {
        MarksByDialogue UsedUp;
        MarksByDialogue SaidLines;
        MarksByDialogue PickedAnswers;

        std::map<std::string, std::map<std::string, std::vector<int>>> PlayedLists;
    };

    int PickList(PickOrder order, int count, std::vector<int>& played);
}
