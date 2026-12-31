// rsa: playback diagnostics and anti-stutter knobs (set by the board from NVS / web UI).
#pragma once

#include <atomic>
#include <cstdint>

struct RsaAudio {
    // Gaps in playback while speaking: no data from the network vs. data waiting but not
    // decoded in time (CPU / bus starvation).
    static inline std::atomic<uint32_t> underrun_net{0};
    static inline std::atomic<uint32_t> underrun_cpu{0};
    // Jitter buffer: after a reset or a network gap, wait until this much audio is queued
    // (or the same time has passed) before playing on. 0 disables it.
    static inline std::atomic<int> prebuffer_ms{180};
    // Listen for the wake word while speaking (voice barge-in). Off saves CPU during speech.
    static inline std::atomic<bool> barge_in{true};
    // v65: while the device is speaking, the mic audio sent to the server is attenuated by
    // up to this many dB (0 = off), so leftover echo stays below the server's speech detector.
    // v66: scaled by volume - nothing up to 66 %, full value at 100 % (square curve).
    // Only the uplink is touched: AEC and the wake word see the audio unchanged.
    static inline std::atomic<int> duck_db{0};
    static inline std::atomic<bool> speaking{false};
    // v69: echo cancellation mode: 0 = off, 1 = always on, 2 = only while the device speaks
    // (there is no echo while it is silent; saves ~1/3 of core 0 when idle).
    static inline std::atomic<int> aec_mode{1};
};
