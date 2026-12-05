// rsa: countdown timer (ported from the "mod music" fork, simplified for Robik).
// The remaining time is shown in the status bar while the device is idle and the
// device rings when it ends. Tick() is called once a second on the main task.
#pragma once

#include <cstdint>
#include <mutex>
#include <string>

// Set by the board: wakes the screen (power-save timer) for alarms and reminders.
inline void (*g_rsa_wake)() = nullptr;

class CountdownTimer {
public:
    static constexpr int kMaxDurationSeconds = 24 * 60 * 60;

    static CountdownTimer& GetInstance() {
        static CountdownTimer instance;
        return instance;
    }

    // Starts the 1 s ticker (call once from the board).
    void Install();
    bool Start(int duration_seconds);
    bool Stop();
    bool IsRunning() const;
    int GetRemainingSeconds() const;
    std::string FormatRemaining() const;
    void Tick();

private:
    CountdownTimer() = default;
    mutable std::mutex mutex_;
    bool running_ = false;
    int64_t end_time_us_ = 0;
};
