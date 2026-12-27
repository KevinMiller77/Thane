#include "LiveFinder.h"

namespace Thane {
    static LiveFinder* s_Finder = nullptr;

    LiveFinder::LiveFinder() : m_Before(s_Finder) {
        s_Finder = this;
    }

    LiveFinder::~LiveFinder() {
        s_Finder = m_Before;
    }

    void LiveFinder::AddMade(const void* live) {
        if (s_Finder)
            s_Finder->m_Found.push_back(live);
    }
}
