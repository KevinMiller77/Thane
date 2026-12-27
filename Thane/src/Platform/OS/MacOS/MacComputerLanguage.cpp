#include <Core/PlatformInfo.h>
#include <Text/ComputerLanguage.h>

#ifdef THN_PLATFORM_MACOS

#include <Foundation/Foundation.hpp>

namespace Thane {
    std::string GetComputerLanguage() {
        NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();

        const NS::Array* languages = NS::Locale::preferredLanguages();
        const std::string first = languages->count() > 0 ? languages->object<NS::String>(0)->utf8String() : "";

        pool->release();

        return first;
    }
}

#endif
