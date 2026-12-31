// rsa: small user preferences shared by the board, the web UI and the AFE (NVS "rsa")
#pragma once

#include "settings.h"
#include "engines/rsa_afe_hooks.h"
#include "rsa_audio_stats.h"

#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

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
    // Mic processing (after reboot): noise suppression, AGC, wake threshold (0 = default, 40..95 %).
    static inline std::atomic<int> mic_ns{0};
    static inline std::atomic<int> mic_agc{0};
    static inline std::atomic<int> wake_thr{0};

    static void Load() {
        Settings s("rsa", false);
        day_from = std::clamp<int>(s.GetInt("day_from", 7), 0, 23);
        day_to = std::clamp<int>(s.GetInt("day_to", 20), 0, 24);
        dim_s = std::clamp<int>(s.GetInt("dim_s", 30), 5, 3600);
        off_s = std::clamp<int>(s.GetInt("off_s", 120), -1, 86400);
        wake_mode = s.GetInt("wake_mode", 95) == 90 ? 90 : 95;
        mic_ns = s.GetInt("mic_ns", 0) != 0;
        mic_agc = s.GetInt("mic_agc", 0) != 0;
        wake_thr = s.GetInt("wake_thr_a", 0);
        RsaAudio::prebuffer_ms = std::clamp<int>(s.GetInt("buf_ms", 180), 0, 600);
        RsaAudio::barge_in = s.GetInt("barge", 1) != 0;
        RsaAudio::duck_db = std::clamp<int>(s.GetInt("duck_db", 0), 0, 24);
        RsaAudio::aec_mode = std::clamp<int>(s.GetInt("aec_mode", 1), 0, 2);
    }

    static void SetBufferMs(int ms) {
        RsaAudio::prebuffer_ms = std::clamp(ms, 0, 600);
        Settings("rsa", true).SetInt("buf_ms", RsaAudio::prebuffer_ms);
    }
    static void SetAecMode(int m) {  // v69: 0 off, 1 on, 2 only while speaking
        RsaAudio::aec_mode = std::clamp(m, 0, 2);
        Settings("rsa", true).SetInt("aec_mode", RsaAudio::aec_mode);
        RsaAfeControlsChanged();
    }
    static void SetDuckDb(int db) {  // v65
        RsaAudio::duck_db = std::clamp(db, 0, 24);
        Settings("rsa", true).SetInt("duck_db", RsaAudio::duck_db);
    }
    static void SetBargeIn(bool on) {
        RsaAudio::barge_in = on;
        Settings("rsa", true).SetInt("barge", on);
    }

    // Live (applied to the running AFE at once) and saved for the next boot.
    // NS / AGC: switched live when the block exists, otherwise saved and the device
    // restarts (the block is built at boot). Returns true when a restart was scheduled.
    static bool SetNs(bool on) {
        mic_ns = on;
        Settings("rsa", true).SetInt("mic_ns", on);
        return !RsaAfeSetNs(on) && on && RestartSoon();
    }
    static bool SetAgc(bool on) {
        mic_agc = on;
        Settings("rsa", true).SetInt("mic_agc", on);
        return !RsaAfeSetAgc(on) && on && RestartSoon();
    }
    static bool RestartSoon() {
        xTaskCreate([](void*) {
            vTaskDelay(pdMS_TO_TICKS(1500));
            esp_restart();
        }, "rsa_restart", 2048, nullptr, 5, nullptr);
        return true;
    }
    static void SetWakeThr(int pct) {
        wake_thr = (pct >= 40 && pct <= 95) ? pct : 0;
        RsaAfeSetWakeThreshold(wake_thr);
        Settings("rsa", true).SetInt("wake_thr_a", wake_thr);
    }

    static void SaveMic(int ns, int agc, int thr) {
        mic_ns = ns != 0;
        mic_agc = agc != 0;
        wake_thr = (thr >= 40 && thr <= 95) ? thr : 0;
        Settings s("rsa", true);
        s.SetInt("mic_ns", mic_ns);
        s.SetInt("mic_agc", mic_agc);
        s.SetInt("wake_thr_a", wake_thr);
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
