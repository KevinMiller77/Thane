#include <Core/PlatformInfo.h>
#include <Text/ComputerLanguage.h>

#ifdef THN_PLATFORM_MACOS

#include <Foundation/Foundation.hpp>

namespace Thane {
    std::vector<std::string> GetComputerLanguages() {
        NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();

        const NS::Array* preferred = NS::Locale::preferredLanguages();
        std::vector<std::string> languages;
        for (NS::UInteger i = 0; i < preferred->count(); i++)
            languages.push_back(preferred->object<NS::String>(i)->utf8String());

        pool->release();

        return languages;
    }
}

#endif
