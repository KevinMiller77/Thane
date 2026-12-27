#include "DialogueWriter.h"

#include "DialogueWords.h"

namespace Thane {
    static YAML::Node WriteStep(const DialogueStep& step) {
        YAML::Node saved(YAML::NodeType::Map);
        if (!step.By.empty())
            saved[Str::By] = step.By;
        if (step.Say) {
            YAML::Node words;
            step.Say->Save(words);
            saved[Str::Say] = words;
        }
        if (!step.Notes.empty())
            saved[Str::Notes] = step.Notes;

        return saved;
    }

    YAML::Node WriteSteps(const std::vector<DialogueStep>& steps) {
        YAML::Node saved(YAML::NodeType::Sequence);
        for (const DialogueStep& step : steps)
            saved.push_back(WriteStep(step));

        return saved;
    }
}
