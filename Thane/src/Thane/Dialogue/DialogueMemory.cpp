#include "DialogueMemory.h"

#include <algorithm>

namespace Thane {
    bool HasMark(const MarksByDialogue& marks, const std::string& dialogue, const std::string& mark) {
        const auto known = marks.find(dialogue);
        return known != marks.end() && std::find(known->second.begin(), known->second.end(), mark) != known->second.end();
    }

    void AddMark(MarksByDialogue& marks, const std::string& dialogue, const std::string& mark) {
        if (!HasMark(marks, dialogue, mark))
            marks[dialogue].push_back(mark);
    }
}
