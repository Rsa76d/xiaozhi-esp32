// rsa: live-tunable ST7735S contrast (VCOM) and gamma curve, stored in NVS ("rsa")
#pragma once

#include "settings.h"

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_interface.h>

#include <algorithm>
#include <cstdio>
#include <atomic>

class RsaLcd {
public:
    static constexpr int kDefaultVcom = 0x0E;  // VMCTR1, 0..63
    static constexpr int kDefaultGamma = 2;    // GAMSET curve 1..4

    static void Attach(esp_lcd_panel_io_handle_t io, bool ili9341 = false) {
        io_ = io;
        ili_ = ili9341;
        Settings settings("rsa", false);
        SetVcom(settings.GetInt(Key("vcom"), ili_ ? kIliDefaultVcom : kDefaultVcom), false);
        SetGamma(settings.GetInt(Key("gamma"), ili_ ? 1 : kDefaultGamma), false);
    }

    // v37: ILI9341 has its own NVS keys (values mean something else than on ST7735)
    static constexpr int kIliDefaultVcom = 16;  // C7 = 0x80 | (v * 2): factory 0xA0
    static constexpr int kIliGammaSets = 3;
    static const char* Key(const char* what) {
        static char buf[16];
        snprintf(buf, sizeof(buf), "%s_%s", ili_ ? "ili" : "lcd", what);
        return buf;
    }

    static void SetVcom(int v, bool save = true) {
        v = std::clamp(v, 0, 63);
        vcom_ = v;
        if (io_) {
            if (ili_) {
                uint8_t d = static_cast<uint8_t>(0x80 | (v * 2));  // VMCTR2: VCOM offset
                esp_lcd_panel_io_tx_param(io_, 0xC7, &d, 1);
            } else {
                uint8_t d = static_cast<uint8_t>(v);
                esp_lcd_panel_io_tx_param(io_, 0xC5, &d, 1);
            }
        }
        if (save) {
            Settings settings("rsa", true);
            settings.SetInt(Key("vcom"), v);
        }
    }

    static void SetGamma(int g, bool save = true) {
        g = std::clamp(g, 1, ili_ ? kIliGammaSets : 4);
        gamma_ = g;
        if (io_ && ili_) {
            // ILI9341 supports only GC0, curves are set by the positive/negative tables
            static const uint8_t kPos[kIliGammaSets][15] = {
                // 1: Espressif driver default (soft)
                {0x1F, 0x36, 0x36, 0x3A, 0x0C, 0x05, 0x4F, 0x87, 0x3C, 0x08, 0x11, 0x35, 0x19, 0x13, 0x00},
                // 2: Adafruit / TFT_eSPI
                {0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00},
                // 3: LCDWIKI 2.8" module (punchy)
                {0x0F, 0x26, 0x24, 0x0B, 0x0E, 0x09, 0x54, 0xA8, 0x46, 0x0C, 0x17, 0x09, 0x0F, 0x07, 0x00},
            };
            static const uint8_t kNeg[kIliGammaSets][15] = {
                {0x00, 0x09, 0x09, 0x05, 0x13, 0x0A, 0x30, 0x78, 0x43, 0x07, 0x0E, 0x0A, 0x26, 0x2C, 0x1F},
                {0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F},
                {0x00, 0x19, 0x1B, 0x04, 0x10, 0x07, 0x2A, 0x47, 0x39, 0x03, 0x06, 0x06, 0x30, 0x38, 0x0F},
            };
            uint8_t gc = 0x01;
            esp_lcd_panel_io_tx_param(io_, 0x26, &gc, 1);
            esp_lcd_panel_io_tx_param(io_, 0xE0, kPos[g - 1], 15);
            esp_lcd_panel_io_tx_param(io_, 0xE1, kNeg[g - 1], 15);
        } else if (io_) {
            uint8_t d = static_cast<uint8_t>(1 << (g - 1));  // GC0..GC3
            esp_lcd_panel_io_tx_param(io_, 0x26, &d, 1);
        }
        if (save) {
            Settings settings("rsa", true);
            settings.SetInt(Key("gamma"), g);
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
        // ILI9341: images are already boosted, so software contrast starts off
        SetContrast(settings.GetInt(Key("contrast"), ili_ ? 0 : kDefaultContrast), false);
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
            settings.SetInt(Key("contrast"), k);
        }
    }

    static int contrast() { return contrast_.load(); }
    static int vcom() { return vcom_.load(); }
    static int gamma() { return gamma_.load(); }
    static bool available() { return io_ != nullptr; }
    static bool contrast_available() { return orig_draw_ != nullptr; }
    static int gamma_max() { return ili_ ? kIliGammaSets : 4; }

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
    static inline bool ili_ = false;
    static inline std::atomic<int> vcom_{kDefaultVcom};
    static inline std::atomic<int> gamma_{kDefaultGamma};
};
