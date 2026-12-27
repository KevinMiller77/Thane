#include "DialogueWriter.h"

#include <Storage/VariablesYAML.h>
#include <Utils/EnumNames.h>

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

    static void WriteWhen(YAML::Node& saved, const StepOrAnswer& written) {
        if (!written.Name.empty())
            saved[Str::Name] = written.Name;

        YAML::Node conditions;
        written.If.Save(conditions);
        if (conditions.size() > 0)
            saved[Str::If] = conditions;

        if (written.Once)
            saved[Str::Once] = GetEnumNames<Once>().at(*written.Once);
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

        if (written.JumpTo)
            saved[Str::JumpTo] = WriteTarget(*written.JumpTo);
        if (written.Visit)
            saved[Str::Visit] = WriteTarget(*written.Visit);
        if (written.Ends)
            saved[Str::End] = true;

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
        WriteWhen(saved, answer);
        saved[Str::Say] = WriteWords(answer.Say);
        if (answer.Reason)
            saved[Str::Reason] = WriteWords(*answer.Reason);

        WriteShared(saved, answer);
        if (!answer.Then.empty())
            saved[Str::Then] = WriteSteps(answer.Then);

        return saved;
    }

    static YAML::Node WriteStep(const DialogueStep& step) {
        YAML::Node saved(YAML::NodeType::Map);
        WriteWhen(saved, step);
        if (!step.By.empty())
            saved[Str::By] = step.By;
        if (step.Say)
            saved[Str::Say] = WriteWords(*step.Say);
        for (const DialogueAnswer& answer : step.Answers)
            saved[Str::Answers].push_back(WriteAnswer(answer));
        if (step.Seconds)
            saved[Str::Seconds] = *step.Seconds;

        if (!step.Then.empty())
            saved[Str::Then] = WriteSteps(step.Then);
        if (!step.Else.empty())
            saved[Str::Else] = WriteSteps(step.Else);

        if (step.Pick != PickOrder::Random)
            saved[Str::Pick] = GetEnumNames<PickOrder>().at(step.Pick);
        for (const std::vector<DialogueStep>& steps : step.OneOf)
            saved[Str::OneOf].push_back(steps.size() == 1 ? WriteStep(steps[0]) : WriteSteps(steps));

        WriteShared(saved, step);

        return saved;
    }

    YAML::Node WriteSteps(const std::vector<DialogueStep>& steps) {
        YAML::Node saved(YAML::NodeType::Sequence);
        for (const DialogueStep& step : steps)
            saved.push_back(WriteStep(step));

        return saved;
    }
}
