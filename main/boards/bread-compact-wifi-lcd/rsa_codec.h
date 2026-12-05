// rsa: simplex I2S codec with adjustable mic gain and level metering (mic in / speaker out)
#pragma once

#include "codecs/no_audio_codec.h"
#include "settings.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>

class RsaSimplexCodec : public NoAudioCodecSimplex {
public:
    using NoAudioCodecSimplex::NoAudioCodecSimplex;

    // Peak levels 0..100 (dBFS mapped from -60..0), read by the UI.
    static inline std::atomic<int> in_level{0};
    static inline std::atomic<int> out_level{0};

    static constexpr int kMaxMicGainDb = 24;

    void LoadMicGain() {
        Settings settings("rsa", false);
        ApplyMicGain(settings.GetInt("mic_gain_db", 0));
    }

    void SetMicGainDb(int db) {
        ApplyMicGain(db);
        Settings settings("rsa", true);
        settings.SetInt("mic_gain_db", mic_gain_db_.load());
    }

    int mic_gain_db() const { return mic_gain_db_.load(); }

protected:
    int Read(int16_t* dest, int samples) override {
        int n = NoAudioCodecSimplex::Read(dest, samples);
        const int gain = gain_q8_.load();
        int peak = 0;
        for (int i = 0; i < n; i++) {
            int32_t v = dest[i];
            if (gain != 256) {
                v = (v * gain) >> 8;
                v = std::clamp<int32_t>(v, -32767, 32767);
                dest[i] = static_cast<int16_t>(v);
            }
            peak = std::max(peak, static_cast<int>(std::abs(v)));
        }
        in_level.store(PeakToPercent(peak), std::memory_order_relaxed);
        return n;
    }

    int Write(const int16_t* data, int samples) override {
        int peak = 0;
        for (int i = 0; i < samples; i++) {
            peak = std::max(peak, std::abs(static_cast<int>(data[i])));
        }
        // the base class scales by (volume/100)^2, mirror that for the meter
        const float vol = output_volume() / 100.0f;
        out_level.store(PeakToPercent(static_cast<int>(peak * vol * vol)), std::memory_order_relaxed);
        return NoAudioCodecSimplex::Write(data, samples);
    }

private:
    std::atomic<int> gain_q8_{256};
    std::atomic<int> mic_gain_db_{0};

    void ApplyMicGain(int db) {
        db = std::clamp(db, 0, kMaxMicGainDb);
        mic_gain_db_.store(db);
        gain_q8_.store(static_cast<int>(std::pow(10.0f, db / 20.0f) * 256.0f));
    }

    static int PeakToPercent(int peak) {
        if (peak <= 32) {
            return 0;
        }
        float db = 20.0f * std::log10(peak / 32767.0f);  // -60..0
        return std::clamp(static_cast<int>((db + 60.0f) * (100.0f / 60.0f)), 0, 100);
    }
};
