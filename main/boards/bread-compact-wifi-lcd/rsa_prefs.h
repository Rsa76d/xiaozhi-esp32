// rsa: small user preferences shared by the board, the web UI and the AFE (NVS "rsa")
#pragma once

#include "settings.h"

#include <algorithm>
#include <atomic>

class RsaPrefs {
public:
    // Day theme hours [day_from, day_to). Applied live.
    static inline std::atomic<int> day_from{7};
    static inline std::atomic<int> day_to{20};
    // Screen dim / off after N seconds idle. Applied after reboot.
    static inline std::atomic<int> dim_s{30};
    static inline std::atomic<int> off_s{120};
    // Wake-word sensitivity: 90 = normal, 95 = high. Applied after reboot.
    static inline std::atomic<int> wake_mode{95};

    static void Load() {
        Settings s("rsa", false);
        day_from = std::clamp<int>(s.GetInt("day_from", 7), 0, 23);
        day_to = std::clamp<int>(s.GetInt("day_to", 20), 0, 24);
        dim_s = std::clamp<int>(s.GetInt("dim_s", 30), 5, 3600);
        off_s = std::clamp<int>(s.GetInt("off_s", 120), -1, 86400);
        wake_mode = s.GetInt("wake_mode", 95) == 90 ? 90 : 95;
    }

    static void Save(int from, int to, int dim, int off, int wake) {
        day_from = std::clamp(from, 0, 23);
        day_to = std::clamp(to, 0, 24);
        dim_s = std::clamp(dim, 5, 3600);
        off_s = off < 0 ? -1 : std::clamp(off, dim_s.load() + 1, 86400);
        wake_mode = wake == 90 ? 90 : 95;
        Settings s("rsa", true);
        s.SetInt("day_from", day_from);
        s.SetInt("day_to", day_to);
        s.SetInt("dim_s", dim_s);
        s.SetInt("off_s", off_s);
        s.SetInt("wake_mode", wake_mode);
    }

    static bool IsDay(int hour) {
        int f = day_from, t = day_to;
        return f <= t ? (hour >= f && hour < t) : (hour >= f || hour < t);
    }
};
