// rsa: codec wrapper with adjustable mic gain, level metering and speaker EQ.
// v55: a template over the base codec, so the same features work on the simplex
// I2S build (MAX98357A + ICS-43434) and on the ES8311 + ES7210 AEC board.
#pragma once

#include "codecs/no_audio_codec.h"
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
#include "codecs/box_audio_codec.h"
#endif
#include "settings.h"

// v71: set by RsaPrefs (night mode), called on every output volume change
inline void (*g_rsa_on_volume)(int volume) = nullptr;

#include <esp_ae_eq.h>
#include <esp_log.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <vector>

// v56: false when the codec board did not answer on I2C and a dummy codec is used instead;
// the web / HA / tools code then gets nullptr instead of a wrong cast.
inline bool g_rsa_codec_ok = true;

template <class Base>
class RsaCodecT : public Base {
public:
    using Base::Base;

    // Peak levels 0..100 (dBFS mapped from -60..0), read by the UI.
    static inline std::atomic<int> in_level{0};
    static inline std::atomic<int> out_level{0};

    static constexpr int kMaxMicGainDb = 24;
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
    // v58: own NVS key so the gain tuned for the old ICS-43434 does not stack on top of
    // the ES7210 hardware gain.
    static constexpr const char* kMicGainKey = "mic_gain_es";
#else
    static constexpr const char* kMicGainKey = "mic_gain_db";
#endif

    void LoadMicGain() {
        Settings settings("rsa", false);
        ApplyMicGain(settings.GetInt(kMicGainKey, 0));
        hpf_hz_ = NormalizeHpf(settings.GetInt("mic_hpf", 120));  // v70
    }

    // ---- v70: high-pass filter on the mic channels (before AEC / wake word / uplink).
    // Cuts rumble, hum and the speaker's own bass shaking the case. 0 = off.
    static constexpr int kHpfChoices[5] = {0, 80, 120, 150, 200};
    static int NormalizeHpf(int hz) {
        for (int c : kHpfChoices) if (hz == c) return c;
        return 120;
    }
    void SetHpfHz(int hz) {
        hpf_hz_ = NormalizeHpf(hz);
        Settings("rsa", true).SetInt("mic_hpf", hpf_hz_.load());
    }
    int hpf_hz() const { return hpf_hz_.load(); }

    void SetMicGainDb(int db) {
        ApplyMicGain(db);
        Settings settings("rsa", true);
        settings.SetInt(kMicGainKey, mic_gain_db_.load());
    }

    int mic_gain_db() const { return mic_gain_db_.load(); }

    // ---- 8-band graphic equalizer on the speaker output (peak filters, -12..+12 dB)
    static constexpr int kEqBands = 8;
    static constexpr int kEqMaxDb = 12;
    static constexpr uint32_t kEqFreqs[kEqBands] = {60, 125, 250, 500, 1000, 2000, 4000, 8000};

    void LoadEq() {
        Settings settings("rsa", false);
        std::lock_guard<std::mutex> lock(eq_mutex_);
        for (int i = 0; i < kEqBands; i++) {
            eq_db_[i] = std::clamp<int>(settings.GetInt(EqKey(i), 0), -kEqMaxDb, kEqMaxDb);
        }
        eq_dirty_ = true;
    }

    void SetEq(const std::vector<int>& gains) {
        {
            std::lock_guard<std::mutex> lock(eq_mutex_);
            for (int i = 0; i < kEqBands; i++) {
                eq_db_[i] = i < static_cast<int>(gains.size()) ? std::clamp(gains[i], -kEqMaxDb, kEqMaxDb) : 0;
            }
            eq_dirty_ = true;
        }
        Settings settings("rsa", true);
        for (int i = 0; i < kEqBands; i++) {
            settings.SetInt(EqKey(i), eq_db_[i]);
        }
    }

    std::vector<int> GetEq() {
        std::lock_guard<std::mutex> lock(eq_mutex_);
        return std::vector<int>(eq_db_, eq_db_ + kEqBands);
    }

protected:
    int Read(int16_t* dest, int samples) override {
        int n = Base::Read(dest, samples);
        const int gain = gain_q8_.load();
        // Interleaved input: with a playback reference the layout is mic, ref, mic, ref...
        // Gain and metering touch only the mic channel; the AEC reference stays untouched.
        const int ch = std::max(1, this->input_channels());
        const int mics = std::max(1, ch - (this->input_reference() ? 1 : 0));
        int peak = 0;
        // v70: 2nd-order Butterworth high-pass per mic channel, coefficients cached
        const int hpf = hpf_hz_.load();
        const int sr = this->input_sample_rate();
        if (hpf != hpf_cached_ || sr != hpf_sr_) {
            hpf_cached_ = hpf;
            hpf_sr_ = sr;
            for (auto& z : hpf_z_) z[0] = z[1] = 0.0f;
            if (hpf > 0 && sr > 0) {
                const float w = 2.0f * 3.14159265f * hpf / sr;
                const float cw = std::cos(w), sw = std::sin(w);
                const float alpha = sw / (2.0f * 0.70710678f);
                const float a0 = 1.0f + alpha;
                hb0_ = (1.0f + cw) / 2.0f / a0;
                hb1_ = -(1.0f + cw) / a0;
                hb2_ = hb0_;
                ha1_ = -2.0f * cw / a0;
                ha2_ = (1.0f - alpha) / a0;
            }
        }
        for (int i = 0; i < n; i++) {
            const int c = i % ch;
            if (c >= mics) continue;  // leave the AEC reference untouched
            if (hpf > 0 && c < kMaxHpfCh) {
                // transposed direct form II
                const float x = dest[i];
                auto& z = hpf_z_[c];
                const float y = hb0_ * x + z[0];
                z[0] = hb1_ * x - ha1_ * y + z[1];
                z[1] = hb2_ * x - ha2_ * y;
                dest[i] = static_cast<int16_t>(std::clamp(y, -32767.0f, 32767.0f));
            }
            int32_t v = dest[i];
            if (gain != 256) {
                v = (v * gain) >> 8;
                v = std::clamp<int32_t>(v, -32767, 32767);
                dest[i] = static_cast<int16_t>(v);
            }
            if (i % ch == 0) peak = std::max(peak, static_cast<int>(std::abs(v)));
        }
        in_level.store(PeakToPercent(peak), std::memory_order_relaxed);
        return n;
    }

    // v71: report volume changes (night mode keeps day / night volumes)
    void SetOutputVolume(int volume) override {
        Base::SetOutputVolume(volume);
        if (g_rsa_on_volume) g_rsa_on_volume(volume);
    }

    int Write(const int16_t* data, int samples) override {
        int peak = 0;
        for (int i = 0; i < samples; i++) {
            peak = std::max(peak, std::abs(static_cast<int>(data[i])));
        }
        // the base class scales by (volume/100)^2, mirror that for the meter
        const float vol = this->output_volume() / 100.0f;
        out_level.store(PeakToPercent(static_cast<int>(peak * vol * vol)), std::memory_order_relaxed);
        {
            std::lock_guard<std::mutex> lock(eq_mutex_);
            if (EqActiveLocked()) {
                if (static_cast<int>(eq_buf_.size()) < samples) {
                    eq_buf_.resize(samples);  // grows once to the frame size, then reused
                }
                // v63: headroom - scale down by the largest band boost first, so boosted
                // bands cannot clip (distortion with bands at +12 dB).
                const int pre = eq_pregain_q15_;
                for (int i = 0; i < samples; i++) {
                    eq_buf_[i] = static_cast<int16_t>((static_cast<int32_t>(data[i]) * pre) >> 15);
                }
                esp_ae_eq_process(eq_handle_, samples, reinterpret_cast<esp_ae_sample_t>(eq_buf_.data()),
                                  reinterpret_cast<esp_ae_sample_t>(eq_buf_.data()));
                data = eq_buf_.data();
            }
        }
        return Base::Write(data, samples);
    }

private:
    std::mutex eq_mutex_;
    int eq_db_[kEqBands] = {};
    bool eq_dirty_ = true;
    esp_ae_eq_handle_t eq_handle_ = nullptr;
    std::vector<int16_t> eq_buf_;
    int eq_pregain_q15_ = 32767;  // v63: 1.0 when no band is boosted

    static std::string EqKey(int i) { return "eq" + std::to_string(i); }

    // Opens or updates the filters; false (bypass) when every band is flat.
    bool EqActiveLocked() {
        bool any = false;
        int boost = 0;
        for (int g : eq_db_) {
            any |= g != 0;
            boost = std::max(boost, g);
        }
        if (!any) return false;
        eq_pregain_q15_ = static_cast<int>(std::pow(10.0f, -boost / 20.0f) * 32767.0f);
        const int sr = this->output_sample_rate();
        if (!eq_handle_) {
            esp_ae_eq_filter_para_t para[kEqBands] = {};
            for (int i = 0; i < kEqBands; i++) {
                para[i].filter_type = ESP_AE_EQ_FILTER_PEAK;
                para[i].fc = std::min<uint32_t>(kEqFreqs[i], sr / 2 - 1);
                para[i].q = 1.0f;
                para[i].gain = static_cast<float>(eq_db_[i]);
            }
            esp_ae_eq_cfg_t cfg = {};
            cfg.sample_rate = sr;
            cfg.channel = 1;
            cfg.bits_per_sample = 16;
            cfg.filter_num = kEqBands;
            cfg.para = para;
            if (esp_ae_eq_open(&cfg, &eq_handle_) != ESP_AE_ERR_OK) {
                eq_handle_ = nullptr;
                ESP_LOGE("RsaEq", "esp_ae_eq_open failed");
                return false;
            }
            eq_dirty_ = false;
        } else if (eq_dirty_) {
            for (int i = 0; i < kEqBands; i++) {
                esp_ae_eq_filter_para_t para = {};
                para.filter_type = ESP_AE_EQ_FILTER_PEAK;
                para.fc = std::min<uint32_t>(kEqFreqs[i], sr / 2 - 1);
                para.q = 1.0f;
                para.gain = static_cast<float>(eq_db_[i]);
                esp_ae_eq_set_filter_para(eq_handle_, i, &para);
            }
            eq_dirty_ = false;
        }
        return true;
    }

    std::atomic<int> gain_q8_{256};
    // v70 high-pass state (only touched from the audio input task)
    static constexpr int kMaxHpfCh = 4;
    std::atomic<int> hpf_hz_{120};
    int hpf_cached_ = -1;
    int hpf_sr_ = 0;
    float hb0_ = 1, hb1_ = 0, hb2_ = 0, ha1_ = 0, ha2_ = 0;
    float hpf_z_[kMaxHpfCh][2] = {};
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

// The board's codec type. Kept under the old name so the web UI / HA / tools code is unchanged.
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
using RsaSimplexCodec = RsaCodecT<BoxAudioCodec>;
#else
using RsaSimplexCodec = RsaCodecT<NoAudioCodecSimplex>;
#endif
