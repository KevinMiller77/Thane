#pragma once

#include <functional>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

#include "TimeHandle.h"

namespace Thane {
    class SequenceTask;

    struct SequenceOptions {
        bool UsesAppTime = false;
    };

    class Sequence : public TimeHandle {
    public:
        Sequence() = default;

        Sequence& Do(const std::function<void()>& function);
        Sequence& Wait(float seconds);
        Sequence& Until(const std::function<bool()>& isTrue);

        int GetStep() const;

    THANE_INTERNAL:
        explicit Sequence(const Ref<SequenceTask>& task);

    private:
        bool CanAdd(const char* step) const;

        template<typename Signature>
        OwnedFunction<Signature> Own(const std::function<Signature>& function, const char* step) const;

        Ref<SequenceTask> m_Sequence;
    };
}
