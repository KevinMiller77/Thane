#undef THN_ENGINE
#include <Thane.h>

using namespace Thane;

namespace {
    template<typename T> concept OpensActions   = requires { T::BeginStep(); };
    template<typename T> concept OpensAppStates = requires { T::ApplyChanges(); };
    template<typename T> concept OpensScenes    = requires { T::ApplySwitch(); };
    template<typename T> concept OpensSaves     = requires { T::ApplyRequests(); };
    template<typename T> concept OpensStorage   = requires { T::Shutdown(); };
    template<typename T> concept OpensRenderer  = requires { T::AddAppTime(0.0f); };

    static_assert(!OpensActions<Actions>);
    static_assert(!OpensAppStates<AppStates>);
    static_assert(!OpensScenes<Scenes>);
    static_assert(!OpensSaves<Saves>);
    static_assert(!OpensStorage<Storage>);
    static_assert(!OpensRenderer<Renderer>);
}
