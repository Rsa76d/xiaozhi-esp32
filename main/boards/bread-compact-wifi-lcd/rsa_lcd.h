// rsa: live-tunable ST7735S contrast (VCOM) and gamma curve, stored in NVS ("rsa")
#pragma once

#include "settings.h"

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_interface.h>

#include <algorithm>
#include <atomic>

class RsaLcd {
public:
    static constexpr int kDefaultVcom = 0x0E;  // VMCTR1, 0..63
    static constexpr int kDefaultGamma = 2;    // GAMSET curve 1..4

    static void Attach(esp_lcd_panel_io_handle_t io) {
        io_ = io;
        Settings settings("rsa", false);
        SetVcom(settings.GetInt("lcd_vcom", kDefaultVcom), false);
        SetGamma(settings.GetInt("lcd_gamma", kDefaultGamma), false);
    }

    static void SetVcom(int v, bool save = true) {
        v = std::clamp(v, 0, 63);
        vcom_ = v;
        if (io_) {
            uint8_t d = static_cast<uint8_t>(v);
            esp_lcd_panel_io_tx_param(io_, 0xC5, &d, 1);
        }
        if (save) {
            Settings settings("rsa", true);
            settings.SetInt("lcd_vcom", v);
        }
    }

    static void SetGamma(int g, bool save = true) {
        g = std::clamp(g, 1, 4);
        gamma_ = g;
        if (io_) {
            uint8_t d = static_cast<uint8_t>(1 << (g - 1));  // GC0..GC3
            esp_lcd_panel_io_tx_param(io_, 0x26, &d, 1);
        }
        if (save) {
            Settings settings("rsa", true);
            settings.SetInt("lcd_gamma", g);
        }
    }

    // v18: software contrast. Every flushed area goes through per-channel LUTs
    // (linear stretch around mid-grey) before it is sent to the panel.
    static constexpr int kDefaultContrast = 30;  // 0 = off .. 100

    static void AttachPanel(esp_lcd_panel_handle_t panel) {
        if (!panel || orig_draw_) return;
        orig_draw_ = panel->draw_bitmap;
        panel->draw_bitmap = DrawWithContrast;
        Settings settings("rsa", false);
        SetContrast(settings.GetInt("lcd_contrast", kDefaultContrast), false);
    }

    static void SetContrast(int k, bool save = true) {
        k = std::clamp(k, 0, 100);
        const float c = 1.0f + k * 0.015f;  // 1.0 .. 2.5
        auto build = [c](uint8_t* lut, int max) {
            for (int i = 0; i <= max; i++) {
                float y = 0.5f + (static_cast<float>(i) / max - 0.5f) * c;
                lut[i] = static_cast<uint8_t>(std::clamp(y, 0.0f, 1.0f) * max + 0.5f);
            }
        };
        build(lut_r_, 31);
        build(lut_g_, 63);
        build(lut_b_, 31);
        contrast_ = k;
        if (save) {
            Settings settings("rsa", true);
            settings.SetInt("lcd_contrast", k);
        }
    }

    static int contrast() { return contrast_.load(); }
    static int vcom() { return vcom_.load(); }
    static int gamma() { return gamma_.load(); }
    static bool available() { return io_ != nullptr; }

private:
    static esp_err_t DrawWithContrast(esp_lcd_panel_t* panel, int x1, int y1, int x2, int y2, const void* data) {
        if (contrast_.load(std::memory_order_relaxed) > 0 && data) {
            // LVGL buffer, already byte-swapped (big-endian RGB565); rendered fresh every frame.
            uint16_t* px = const_cast<uint16_t*>(static_cast<const uint16_t*>(data));
            const int n = (x2 - x1) * (y2 - y1);
            for (int i = 0; i < n; i++) {
                uint16_t v = static_cast<uint16_t>((px[i] >> 8) | (px[i] << 8));
                v = static_cast<uint16_t>((lut_r_[v >> 11] << 11) | (lut_g_[(v >> 5) & 63] << 5) | lut_b_[v & 31]);
                px[i] = static_cast<uint16_t>((v >> 8) | (v << 8));
            }
        }
        return orig_draw_(panel, x1, y1, x2, y2, data);
    }

    static inline esp_err_t (*orig_draw_)(esp_lcd_panel_t*, int, int, int, int, const void*) = nullptr;
    static inline uint8_t lut_r_[32];
    static inline uint8_t lut_g_[64];
    static inline uint8_t lut_b_[32];
    static inline std::atomic<int> contrast_{0};
    static inline esp_lcd_panel_io_handle_t io_ = nullptr;
    static inline std::atomic<int> vcom_{kDefaultVcom};
    static inline std::atomic<int> gamma_{kDefaultGamma};
};
