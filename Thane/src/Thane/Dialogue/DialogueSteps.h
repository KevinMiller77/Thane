#pragma once

#include <map>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Dialogue/DialogueEnums.h>
#include <Storage/Variables.h>
#include <Text/Text.h>
#include <Utils/Compare.h>
#include <Utils/GUID.h>

namespace Thane {
    struct DialogueAnswer;
    struct DialogueStep;

    template<typename T>
    class StepWords {
    public:
        T& If(const std::string& name, const Variables::Value& value);
        T& If(const std::string& name, Compare op, const Variables::Value& value);
        T& OrIf(const std::string& name, const Variables::Value& value);
        T& OrIf(const std::string& name, Compare op, const Variables::Value& value);
        T& Once(Thane::Once once);
        T& Name(const std::string& name);
        T& Notes(const std::map<std::string, std::string>& notes);

        T& Set(const std::string& name, const Variables::Value& value);
        T& Add(const std::string& name, const Variables::Value& value);
        T& Send(const std::string& name, const Variables& values = {});
        T& SendAndWait(const std::string& name, const Variables& values = {});
        T& JumpTo(const std::string& part, const GUID& dialogue = {});
        T& Visit(const std::string& part, const GUID& dialogue = {});
        T& End();

    private:
        T& GetThis() { return static_cast<T&>(*this); }
    };

    class Answer;

    class DialogueSteps : public StepWords<DialogueSteps> {
    public:
        DialogueSteps();
        DialogueSteps(const DialogueSteps& other);
        DialogueSteps& operator=(const DialogueSteps& other);
        ~DialogueSteps();

        DialogueSteps& Say(const Text& words);
        DialogueSteps& Say(const std::string& speaker, const Text& words);
        DialogueSteps& Answers(const std::vector<Answer>& answers);
        DialogueSteps& Seconds(float seconds);

        DialogueSteps& Then(const DialogueSteps& steps);
        DialogueSteps& Else(const DialogueSteps& steps);
        DialogueSteps& OneOf(const std::vector<DialogueSteps>& lists, PickOrder order = PickOrder::Random);
        DialogueSteps& Step();

    THANE_INTERNAL:
        explicit DialogueSteps(const std::vector<DialogueStep>& steps);
        const std::vector<DialogueStep>& GetAll() const { return m_Steps; }

    private:
        DialogueStep& AddStep();
        DialogueStep& GetLast();

        std::vector<DialogueStep> m_Steps;

        friend class StepWords<DialogueSteps>;
    };

    class Answer : public StepWords<Answer> {
    public:
        explicit Answer(const Text& words);
        Answer(const Answer& other);
        Answer& operator=(const Answer& other);
        ~Answer();

        Answer& Reason(const Text& words);
        Answer& Then(const DialogueSteps& steps);

    private:
        DialogueAnswer& GetLast() { return *m_Answer; }

        Scope<DialogueAnswer> m_Answer;

        friend class StepWords<Answer>;
        friend class DialogueSteps;
    };
}
