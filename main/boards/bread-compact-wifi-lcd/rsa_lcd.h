// rsa: live-tunable ST7735S contrast (VCOM) and gamma curve, stored in NVS ("rsa")
#pragma once

#include "settings.h"

#include <esp_lcd_panel_io.h>

#include <algorithm>
#include <atomic>

class RsaLcd {
public:
    static constexpr int kDefaultVcom = 0x0E;  // VMCTR1, 0..63
    static constexpr int kDefaultGamma = 1;    // GAMSET curve 1..4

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

    static int vcom() { return vcom_.load(); }
    static int gamma() { return gamma_.load(); }
    static bool available() { return io_ != nullptr; }

private:
    static inline esp_lcd_panel_io_handle_t io_ = nullptr;
    static inline std::atomic<int> vcom_{kDefaultVcom};
    static inline std::atomic<int> gamma_{kDefaultGamma};
};
