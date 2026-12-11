#pragma once
#include <chrono>

namespace TheWarden {

class Timer {
public:
    using Clock = std::chrono::steady_clock;
    using TP    = std::chrono::time_point<Clock>;

    Timer() : m_last(Clock::now()) {}

    float tick() {
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - m_last).count();
        m_last   = now;
        if (dt > 0.1f) dt = 0.1f; // cap at 100ms
        return dt;
    }

    void reset() { m_last = Clock::now(); }

private:
    TP m_last;
};

} // namespace TheWarden
