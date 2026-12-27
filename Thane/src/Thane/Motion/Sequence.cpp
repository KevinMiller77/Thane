#include "Sequence.h"

#include <Scene/RunningScript.h>
#include <Utils/Logging.h>

#include "SequenceTask.h"

namespace Thane {
    Sequence::Sequence(const Ref<SequenceTask>& task)
        : TimeHandle(task), m_Sequence(task) {}

    // From 1, and 0 when it is over
    int Sequence::GetStep() const {
        return m_Sequence ? m_Sequence->GetStep() : 0;
    }

    // One that couldn't start is empty, and that was an error already
    bool Sequence::CanAdd(const char* step) const {
        if (m_Sequence && !m_Sequence->IsRunning())
            LOG_ERR("[Motion] %s is added to a sequence that is over, so it never comes. Start a new one\n", step);

        return m_Sequence && m_Sequence->IsRunning();
    }

    // As with After, a function given to the sequence of a script belongs to that script, whoever calls
    template<typename Signature>
    OwnedFunction<Signature> Sequence::Own(const std::function<Signature>& function, const char* step) const {
        OwnedFunction<Signature> owned;
        if (const std::optional<ScriptOwners>& owners = m_Sequence->GetFunctionOwners()) {
            const RunningScript asOwner(*owners);
            owned = function;
        }
        else {
            owned = function;
        }

        if (!owned)
            LOG_ERR("[Motion] The function of %s can't be called, so the sequence goes on without this step. Either there is none, or the script that gave it is gone\n", step);

        return owned;
    }

    Sequence& Sequence::Do(const std::function<void()>& function) {
        if (!CanAdd(DoStep::Name))
            return *this;

        if (const OwnedFunction<void()> owned = Own(function, DoStep::Name))
            m_Sequence->Add(CreateRef<DoStep>(owned));

        return *this;
    }
}
