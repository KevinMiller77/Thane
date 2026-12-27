#pragma once

#include "NSArray.hpp"
#include "NSObject.hpp"
#include "NSPrivate.hpp"

namespace NS {
    class Locale : public Referencing<Locale> {
    public:
        static Array* preferredLanguages();
    };
}

_NS_INLINE NS::Array* NS::Locale::preferredLanguages() {
    return Object::sendMessage<Array*>(_NS_PRIVATE_CLS(NSLocale), _NS_PRIVATE_SEL(preferredLanguages));
}
