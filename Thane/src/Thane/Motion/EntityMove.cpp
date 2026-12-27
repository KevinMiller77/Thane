#include "EntityMove.h"

#include <Scene/Components.h>
#include <Utils/Logging.h>

namespace Thane {
    EntityMove::EntityMove(const Entity& entity, const std::function<void()>& onDone, const Ref<ScriptOwner>& owner)
        : ListedTask(false, owner), m_Entity(entity), m_OnDone(onDone) {}

    bool EntityMove::CanStart() const {
        if (!m_Entity.IsValid())
            LOG_ERR("[Motion] %s is given an entity that isn't there, so nothing is started\n", GetName());

        return m_Entity.IsValid();
    }

    Vec3f EntityMove::GetPlace() const {
        return m_Entity.GetWorldTransform().Translation;
    }

    void EntityMove::BeginStep(float dt) {
        m_Entity.SetWorldTranslation(FindNextPlace(GetPlace(), dt));
    }

    void EntityMove::EndStep() {
        const Vec3f place = GetPlace();
        NoteStep(place);
        if (!IsThere(place))
            return;

        m_HasArrived = true;
        Finish();
    }

    // One that didn't get there by itself is put there
    void EntityMove::RunToEnd() {
        if (m_Entity.IsValid()) {
            if (!m_HasArrived)
                m_Entity.SetWorldTranslation(GetGoal(GetPlace()));

            m_OnDone();
        }

        LetGoOfFunctions();
    }

    void EntityMove::LetGoOfFunctions() {
        m_OnDone = OwnedFunction<void()>();
    }
}
