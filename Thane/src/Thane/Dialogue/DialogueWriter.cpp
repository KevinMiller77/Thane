#include "DialogueWriter.h"

#include <Storage/VariablesYAML.h>

#include "DialogueWords.h"

namespace Thane {
    static YAML::Node WriteEffects(const std::vector<VariableEffect>& effects) {
        YAML::Node saved(YAML::NodeType::Map);
        for (const VariableEffect& effect : effects)
            saved[effect.Name] = effect.Value;

        return saved;
    }

    static YAML::Node WriteTarget(const DialogueTarget& target) {
        if (!target.Dialogue.IsValid())
            return YAML::Node(target.Part);

        YAML::Node saved(YAML::NodeType::Map);
        saved[Str::Dialogue] = target.Dialogue.ToString();
        saved[Str::Part] = target.Part;

        return saved;
    }

    static void WriteShared(YAML::Node& saved, const StepOrAnswer& written) {
        if (!written.Set.empty())
            saved[Str::Set] = WriteEffects(written.Set);
        if (!written.Add.empty())
            saved[Str::Add] = WriteEffects(written.Add);

        if (written.Send) {
            saved[Str::Send] = written.Send->Name;
            if (!written.Send->Values.IsEmpty())
                saved[Str::Values] = written.Send->Values.Save();
            if (written.Send->Waits)
                saved[Str::Waits] = true;
        }

        if (written.Go)
            saved[Str::Go] = WriteTarget(*written.Go);
        if (written.Visit)
            saved[Str::Visit] = WriteTarget(*written.Visit);

        if (!written.Notes.empty())
            saved[Str::Notes] = written.Notes;
    }

    static YAML::Node WriteWords(const Text& words) {
        YAML::Node saved;
        words.Save(saved);

        return saved;
    }

    static YAML::Node WriteAnswer(const DialogueAnswer& answer) {
        YAML::Node saved(YAML::NodeType::Map);
        saved[Str::Say] = WriteWords(answer.Say);

        WriteShared(saved, answer);
        if (!answer.Then.empty())
            saved[Str::Then] = WriteSteps(answer.Then);

        return saved;
    }

    static YAML::Node WriteStep(const DialogueStep& step) {
        YAML::Node saved(YAML::NodeType::Map);
        if (!step.By.empty())
            saved[Str::By] = step.By;
        if (step.Say)
            saved[Str::Say] = WriteWords(*step.Say);
        for (const DialogueAnswer& answer : step.Answers)
            saved[Str::Answers].push_back(WriteAnswer(answer));

        WriteShared(saved, step);
        if (step.Ends)
            saved[Str::End] = true;

        return saved;
    }

    YAML::Node WriteSteps(const std::vector<DialogueStep>& steps) {
        YAML::Node saved(YAML::NodeType::Sequence);
        for (const DialogueStep& step : steps)
            saved.push_back(WriteStep(step));

        return saved;
    }
}
