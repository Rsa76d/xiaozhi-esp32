// rsa: live controls for the running AFE (noise suppression, AGC, wake-word threshold).
// Return false when no AFE instance is running or the block was not built at boot
// (NS / AGC are built only when enabled in NVS; switching them on needs a reboot). Board code calls them from the web UI / HA.
#pragma once

#include <atomic>
#include <cstdint>

// rsa: wake-word diagnostics, updated by the AFE processing task.
struct RsaWakeStats {
    static inline std::atomic<uint32_t> frames{0};          // AFE frames fetched (any mode)
    static inline std::atomic<uint32_t> speech{0};          // VAD speech starts while waiting for the word
    static inline std::atomic<uint32_t> detections{0};      // wake words recognised
    static inline std::atomic<bool> wakenet_on{false};      // WakeNet actually enabled in the AFE
};

bool RsaAfeSetNs(bool on);
// v69: re-apply AFE controls (AEC mode / speaking state changed).
void RsaAfeControlsChanged();
bool RsaAfeSetAgc(bool on);
// pct 40..95 sets the WakeNet threshold, anything else restores the model default.
bool RsaAfeSetWakeThreshold(int pct);
