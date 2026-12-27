#pragma once

#include <vector>

namespace Thane {
    class LiveFinder {
    public:
        LiveFinder();
        ~LiveFinder();

        LiveFinder(const LiveFinder&) = delete;
        LiveFinder& operator=(const LiveFinder&) = delete;

        const std::vector<const void*>& GetFound() const { return m_Found; }

        static void AddMade(const void* live);

    private:
        std::vector<const void*> m_Found;
        LiveFinder* m_Before = nullptr;
    };
}
