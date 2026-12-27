#pragma once

#include <chrono>
#include <deque>
#include <mutex>
#include <string>

#include <Thane.h>

namespace Demo {
    class RecentLines {
    public:
        void Add(const std::string& text);
        std::string Write() const;
        std::string GetLast() const;

    private:
        struct Line {
            std::chrono::system_clock::time_point When;
            std::string Text;
        };

        mutable std::mutex m_Mutex;
        std::deque<Line> m_Lines;
    };

    struct Recording {
        RecentLines CameIn;
        RecentLines GameSaw;
        RecentLines Log;
    };

    std::string DescribeTime(std::chrono::system_clock::time_point when, const char* format);
    std::string DescribeInput(Thane::Event& event);
}
