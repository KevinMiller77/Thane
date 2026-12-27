#include "DialogueMemory.h"

#include <algorithm>

#include <Utils/Random.h>

namespace Thane {
    bool HasMark(const MarksByDialogue& marks, const std::string& dialogue, const std::string& mark) {
        const auto known = marks.find(dialogue);
        return known != marks.end() && std::find(known->second.begin(), known->second.end(), mark) != known->second.end();
    }

    void AddMark(MarksByDialogue& marks, const std::string& dialogue, const std::string& mark) {
        if (!HasMark(marks, dialogue, mark))
            marks[dialogue].push_back(mark);
    }

    // In played are the numbers that aren't left, the last one at the end. The file can have more or fewer lists since it was saved.
    // A new round doesn't begin with the last one of the old round
    int PickList(PickOrder order, int count, std::vector<int>& played) {
        const int last = played.empty() ? -1 : played.back();
        if (order == PickOrder::Next) {
            played = { std::clamp<int>(last + 1, 0, count - 1) };
            return played.back();
        }

        if (order == PickOrder::Random)
            played = { last };

        std::vector<int> left;
        for (int i = 0; i < count; i++) {
            if (std::find(played.begin(), played.end(), i) == played.end())
                left.push_back(i);
        }

        if (left.empty()) {
            played.clear();
            for (int i = 0; i < count; i++) {
                if (i != last || count == 1)
                    left.push_back(i);
            }
        }

        played.push_back(left[Random::Int(0, (int)left.size() - 1)]);
        return played.back();
    }
}
