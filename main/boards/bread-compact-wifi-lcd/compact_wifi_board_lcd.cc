#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/lcd_display.h"
#include "system_reset.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "mcp_server.h"
#include "lamp_controller.h"
#include "led/single_led.h"
#include "power_save_timer.h"
#include "ha_mqtt.h"
#include "rsa_codec.h"
#include "rsa_lcd.h"
#include "rsa_prefs.h"
#include "rsa_web.h"
#include "rsa_static_ip.h"
#include "feat_tools.h"
#include "feat_timer.h"
#if DISPLAY_WIDTH == 160 && DISPLAY_HEIGHT == 128
#include "meadow_bg.h"  // 160x128 meadow, ST7735 only
#define RSA_MEADOW 1
#endif
#ifdef CONFIG_LCD_ILI9341_320X240_RSA
// rsa v35: 320x240 layout - heroine emoji, Japanese day/night backgrounds (from assets),
// big 15-block meters, 2-line subtitles on a dark bar
#define RSA_BIG_UI 1
#include "assets.h"
#include "rsa_heroine.h"
#include "settings.h"
#include <vector>
#include <memory>
#include <esp_random.h>
#include "emoji_collection.h"
#endif

LV_FONT_DECLARE(font_noto_sans_basic_14_1);
#include "lvgl_theme.h"
#include "lvgl_image.h"
#include <ctime>
#include <cstring>
#include <esp_timer.h>

#include <esp_log.h>
#include <driver/i2c_master.h>
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
#include "codecs/dummy_audio_codec.h"
#endif
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <driver/spi_common.h>

#if defined(LCD_TYPE_ILI9341_SERIAL)
#include "esp_lcd_ili9341.h"
#endif

#if defined(LCD_TYPE_GC9A01_SERIAL)
#include "esp_lcd_gc9a01.h"
static const gc9a01_lcd_init_cmd_t gc9107_lcd_init_cmds[] = {
    //  {cmd, { data }, data_size, delay_ms}
    {0xfe, (uint8_t[]){0x00}, 0, 0},
    {0xef, (uint8_t[]){0x00}, 0, 0},
    {0xb0, (uint8_t[]){0xc0}, 1, 0},
    {0xb1, (uint8_t[]){0x80}, 1, 0},
    {0xb2, (uint8_t[]){0x27}, 1, 0},
    {0xb3, (uint8_t[]){0x13}, 1, 0},
    {0xb6, (uint8_t[]){0x19}, 1, 0},
    {0xb7, (uint8_t[]){0x05}, 1, 0},
    {0xac, (uint8_t[]){0xc8}, 1, 0},
    {0xab, (uint8_t[]){0x0f}, 1, 0},
    {0x3a, (uint8_t[]){0x05}, 1, 0},
    {0xb4, (uint8_t[]){0x04}, 1, 0},
    {0xa8, (uint8_t[]){0x08}, 1, 0},
    {0xb8, (uint8_t[]){0x08}, 1, 0},
    {0xea, (uint8_t[]){0x02}, 1, 0},
    {0xe8, (uint8_t[]){0x2A}, 1, 0},
    {0xe9, (uint8_t[]){0x47}, 1, 0},
    {0xe7, (uint8_t[]){0x5f}, 1, 0},
    {0xc6, (uint8_t[]){0x21}, 1, 0},
    {0xc7, (uint8_t[]){0x15}, 1, 0},
    {0xf0,
    (uint8_t[]){0x1D, 0x38, 0x09, 0x4D, 0x92, 0x2F, 0x35, 0x52, 0x1E, 0x0C,
                0x04, 0x12, 0x14, 0x1f},
    14, 0},
    {0xf1,
    (uint8_t[]){0x16, 0x40, 0x1C, 0x54, 0xA9, 0x2D, 0x2E, 0x56, 0x10, 0x0D,
                0x0C, 0x1A, 0x14, 0x1E},
    14, 0},
    {0xf4, (uint8_t[]){0x00, 0x00, 0xFF}, 3, 0},
    {0xba, (uint8_t[]){0xFF, 0xFF}, 2, 0},
};
#endif
 
#define TAG "CompactWifiBoardLCD"

// v77: pick day / night volume for the current time and apply it when the period changes
static void RsaApplyPeriodVolume() {
    time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    if (lt.tm_year < 2025 - 1900) return;  // time not synced yet
    const int night = (RsaPrefs::night_on.load() && RsaPrefs::InNight(lt.tm_hour * 60 + lt.tm_min)) ? 1 : 0;
    if (night == RsaPrefs::night_active.load()) return;
    RsaPrefs::night_active = night;
    const int vol = night ? RsaPrefs::vol_night.load() : RsaPrefs::vol_day.load();
    Application::GetInstance().Schedule([vol, night]() {
        auto codec = Board::GetInstance().GetAudioCodec();
        if (codec && codec->output_volume() != vol) codec->SetOutputVolume(vol);
        ESP_LOGI(TAG, "rsa: %s volume %d", night ? "night" : "day", vol);
    });
}

// rsa: wraps a const RGB565 array as an LVGL image (no copy, no free)
class StaticRgb565Image : public LvglImage {
public:
    StaticRgb565Image(const uint8_t* data, int w, int h) {
        memset(&dsc_, 0, sizeof(dsc_));
        dsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
        dsc_.header.cf = LV_COLOR_FORMAT_RGB565;
        dsc_.header.w = w;
        dsc_.header.h = h;
        dsc_.header.stride = w * 2;
        dsc_.data_size = w * h * 2;
        dsc_.data = data;
    }
    const lv_img_dsc_t* image_dsc() const override { return &dsc_; }
private:
    lv_img_dsc_t dsc_;
};

// rsa: forwards chat lines to Home Assistant (MQTT) in addition to showing them
class HaSpiLcdDisplay : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;
    // rsa: smaller font and wider status line so "HH:MM:SS DD/MM/YYYY" fits next to the Wi-Fi icon
    void SetupUI() override {
        SpiLcdDisplay::SetupUI();
        DisplayLockGuard lock(this);
        if (status_label_) {
            lv_obj_set_style_text_font(status_label_, &font_noto_sans_basic_14_1, 0);
            lv_obj_set_width(status_label_, LV_HOR_RES - 20);
            lv_obj_align(status_label_, LV_ALIGN_CENTER, 9, 0);
        }
        ApplyLowCostStyle();
#ifdef RSA_BIG_UI
        ApplyBigLayout();
#endif
        CreateMeters();
    }
    // rsa v13: cheaper rendering over the background image - opaque bars and
    // no endless subtitle scroll animation (audio was stuttering while speaking)
    void SetTheme(Theme* theme) override {
        SpiLcdDisplay::SetTheme(theme);
        ApplyLowCostStyle();
#ifdef RSA_BIG_UI
        ApplyBigColors();
#endif
    }
#ifdef RSA_BIG_UI
    void ApplyBigLayout() {
        DisplayLockGuard lock(this);
        const int lh = lv_font_get_line_height(lv_obj_get_style_text_font(lv_screen_active(), LV_PART_MAIN));
        if (emoji_box_) lv_obj_align(emoji_box_, LV_ALIGN_CENTER, 0, -6);
        // v46 top bar: Wi-Fi left | state / clock centred in 140 px (90..230) | date right.
        // Measured in noto_sans_basic_14: "Прослуховування..." 124 px, date 71 px.
        // v54: moved left next to the Wi-Fi icon (x 48..188) so it never reaches the date.
        if (status_label_) {
            lv_obj_set_width(status_label_, 140);
            lv_obj_align(status_label_, LV_ALIGN_LEFT_MID, 48, 0);
            lv_obj_set_style_text_align(status_label_, LV_TEXT_ALIGN_LEFT, 0);
            lv_label_set_long_mode(status_label_, LV_LABEL_LONG_SCROLL_CIRCULAR);
        }
        if (notification_label_) {
            lv_obj_set_width(notification_label_, 140);
            lv_obj_align(notification_label_, LV_ALIGN_CENTER, 0, 0);
        }
        if (mute_label_ && !date_label_) {
            date_label_ = lv_label_create(lv_obj_get_parent(mute_label_));
            lv_obj_set_style_text_font(date_label_, &font_noto_sans_basic_14_1, 0);
            lv_label_set_text(date_label_, "");
            lv_obj_move_to_index(date_label_, 0);
        }
        if (bottom_bar_) lv_obj_set_height(bottom_bar_, lh * 2 + 8);
        if (chat_message_label_) {
            lv_obj_set_width(chat_message_label_, LV_HOR_RES - 16);
            lv_obj_set_height(chat_message_label_, lh * 2);
            lv_label_set_long_mode(chat_message_label_, LV_LABEL_LONG_DOT);
        }
        ApplyBigColors();
    }
    lv_obj_t* date_label_ = nullptr;

    // v46: centre shows HH:MM:SS when idle (state text otherwise), right shows the date;
    // while a countdown runs it alternates 2 s timer / 2 s date instead of a blinking popup.
    // v54: the common code writes "HH:MM:SS DD/MM/YYYY" every second. It is wider than
    // the label, so it started a scroll for one frame before we replaced it (the smear).
    // Cut it to HH:MM:SS before it reaches the label; the date lives on the right.
    void SetStatus(const char* status) override {
        if (status && strlen(status) == 19 && status[2] == ':' && status[5] == ':' &&
            status[8] == ' ' && status[11] == '/') {
            char clock[9];
            memcpy(clock, status, 8);
            clock[8] = 0;
            SpiLcdDisplay::SetStatus(clock);
            return;
        }
        SpiLcdDisplay::SetStatus(status);
    }

    void UpdateStatusBar(bool update_all = false) override {
        SpiLcdDisplay::UpdateStatusBar(update_all);
        time_t now = time(nullptr);
        struct tm tm_now;
        localtime_r(&now, &tm_now);
        if (tm_now.tm_year < 2025 - 1900) return;
        char right[24];
        bool timer = false;
        auto& cd = CountdownTimer::GetInstance();
        if (cd.IsRunning() && (now / 2) % 2 == 0) {
            std::string r = cd.FormatRemaining();
            if (!r.empty()) {
                snprintf(right, sizeof(right), "Т %s", r.c_str());
                timer = true;
            }
        }
        if (!timer) strftime(right, sizeof(right), "%d.%m.%Y", &tm_now);
        DisplayLockGuard lock(this);
        if (date_label_) {
            lv_label_set_text(date_label_, right);
            lv_obj_set_style_text_color(date_label_, timer ? lv_color_hex(0xffcc33) : lv_color_white(), 0);
        }
    }

    void ApplyBigColors() {
        DisplayLockGuard lock(this);
        const lv_color_t bar = lv_color_hex(0x0e1626), txt = lv_color_white();
        for (lv_obj_t* o : {top_bar_, bottom_bar_}) {
            if (o) {
                lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
                lv_obj_set_style_bg_color(o, bar, 0);
            }
        }
        for (lv_obj_t* o : {network_label_, status_label_, notification_label_, mute_label_,
                            battery_label_, chat_message_label_, date_label_}) {
            if (o) lv_obj_set_style_text_color(o, txt, 0);
        }
    }
#endif
    // rsa v14: level meters (left = mic, right = speaker) and time-sliced rendering:
    // while speaking the screen refreshes ~5 fps so audio gets the memory bus.
    // v33: segmented VU meters (yoRadio style): blue blocks, white peak-hold block on top.
    // Each block is its own opaque square object; only blocks that change get redrawn.
    struct SegMeter {
#ifdef RSA_BIG_UI
        static constexpr int kSegs = 15;
        static constexpr int kW = 14, kH = 6, kGap = 3;
#else
        static constexpr int kSegs = 12;
        static constexpr int kW = 7, kH = 4, kGap = 2;
#endif
        lv_obj_t* seg[kSegs] = {};
        uint8_t state[kSegs] = {};  // 0 off, 1 lit, 2 peak
        int level = 0;              // shown level, 0..kSegs (fast attack, slow release)
        int peak = 0;               // peak-hold block, 0 = none
        int hold = 0;               // ticks left before the peak starts falling

        void Create(lv_obj_t* parent, lv_align_t align, int x) {
            const int total = kSegs * (kH + kGap) - kGap;
            for (int i = 0; i < kSegs; i++) {
                lv_obj_t* o = lv_obj_create(parent);
                lv_obj_remove_style_all(o);
                lv_obj_set_size(o, kW, kH);
                // block 0 at the bottom
                lv_obj_align(o, align, x, total / 2 - kH / 2 - i * (kH + kGap));
                lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
                lv_obj_set_style_bg_color(o, Color(0, i), 0);
                lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
                seg[i] = o;
            }
        }

        static lv_color_t Color(int st, int i) {
#ifdef RSA_BIG_UI
            if (st == 1) {  // lit: green -> yellow -> red, like a studio VU
                return lv_color_hex(i < 9 ? 0x4cd964 : i < 12 ? 0xffcc33 : 0xff4d4d);
            }
            if (st == 2) {  // v43: peak hold in purple (v45), stands out from green/yellow/red
                return lv_color_hex(0xc040ff);
            }
#else
            (void)i;
#endif
            switch (st) {
                case 1: return lv_color_hex(0x58b4f5);  // lit: light blue
                case 2: return lv_color_hex(0xffffff);  // peak: white
                default: return lv_color_hex(0x16283a); // off: dark blue
            }
        }

        void Update(int percent) {  // percent 0..100
            int target = (percent * kSegs + 50) / 100;
            level = target >= level ? target : std::max(target, level - 1);
            if (level >= peak) {
                peak = level;
                hold = 6;  // ~0.6 s
            } else if (hold > 0) {
                hold--;
            } else {
                peak--;
            }
            for (int i = 0; i < kSegs; i++) {
                uint8_t st = i < level ? 1 : 0;
                if (peak > 0 && i == peak - 1 && peak > level) st = 2;
                if (peak > 0 && i == peak - 1 && peak == level) st = 2;  // top lit block shows as peak
                if (st != state[i]) {
                    state[i] = st;
                    lv_obj_set_style_bg_color(seg[i], Color(st, i), 0);
                }
            }
        }
    };
    SegMeter mic_meter_;
    SegMeter spk_meter_;
    bool slow_refresh_ = false;

    void CreateMeters() {
        lv_obj_t* layer = lv_screen_active();
#ifdef RSA_BIG_UI
        mic_meter_.Create(layer, LV_ALIGN_LEFT_MID, 6);
        spk_meter_.Create(layer, LV_ALIGN_RIGHT_MID, -6);
#else
        mic_meter_.Create(layer, LV_ALIGN_LEFT_MID, 2);
        spk_meter_.Create(layer, LV_ALIGN_RIGHT_MID, -2);
#endif
        lv_timer_create([](lv_timer_t* t) {
            static_cast<HaSpiLcdDisplay*>(lv_timer_get_user_data(t))->OnMeterTick();
        }, 100, this);
    }

    void OnMeterTick() {  // runs in the LVGL task
        // While speaking the screen refreshes at most every 200 ms.
        const bool speaking = Application::GetInstance().GetDeviceState() == kDeviceStateSpeaking;
        if (speaking != slow_refresh_) {
            slow_refresh_ = speaking;
            if (auto refr = lv_display_get_refr_timer(lv_display_get_default())) {
                lv_timer_set_period(refr, speaking ? 200 : LV_DEF_REFR_PERIOD);
            }
        }
        if (!speaking) {
            RsaSimplexCodec::out_level.store(0, std::memory_order_relaxed);
        }
        mic_meter_.Update(RsaSimplexCodec::in_level.load(std::memory_order_relaxed));
        spk_meter_.Update(RsaSimplexCodec::out_level.load(std::memory_order_relaxed));
#ifdef RSA_BIG_UI
        Animate(speaking, RsaSimplexCodec::out_level.load(std::memory_order_relaxed));
#endif
    }

#ifdef RSA_BIG_UI
    // v44: "alive" heroine - tiny opaque patches over the 150x150 emoji, so only a few hundred
    // pixels are redrawn: mouth follows the speaker level, eyes blink and glance aside.
    enum { kMouth1, kMouth2, kBlink, kLookL, kLookR, kAnimCount };
    const lv_img_dsc_t* anim_[kAnimCount] = {};
    lv_obj_t* mouth_ = nullptr;
    lv_obj_t* eyes_ = nullptr;
    int mouth_frame_ = 0;
    int eye_frame_ = -1;
    int eye_hold_ = 0;
    int eye_next_ = 30;
    std::atomic<bool> eyes_ok_{false};  // current emotion has the default open eyes
    std::string cur_emotion_;

public:
    void SetAnimFrames(const lv_img_dsc_t* const* frames, int mx, int my, int ex, int ey) {
        DisplayLockGuard lock(this);
        for (int i = 0; i < kAnimCount; i++) anim_[i] = frames ? frames[i] : nullptr;
        if (!emoji_image_) return;
        auto patch = [this]() {
            lv_obj_t* o = lv_image_create(emoji_image_);
            lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
            return o;
        };
        if (!mouth_) { mouth_ = patch(); eyes_ = patch(); }
        lv_obj_set_pos(mouth_, mx, my);
        lv_obj_set_pos(eyes_, ex, ey);
        lv_obj_add_flag(mouth_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(eyes_, LV_OBJ_FLAG_HIDDEN);
        mouth_frame_ = 0;
        eye_frame_ = -1;
        eye_hold_ = 0;
    }

    std::string current_emotion() {
        DisplayLockGuard lock(this);
        return cur_emotion_.empty() ? std::string("neutral") : cur_emotion_;
    }

    bool SetEmotion(const char* emotion) override {
        const bool ok = SpiLcdDisplay::SetEmotion(emotion);
        eyes_ok_ = emotion && strcmp(emotion, "neutral") == 0;
        if (emotion) {
            DisplayLockGuard lock(this);
            cur_emotion_ = emotion;
        }
        return ok;
    }

private:
    static int Rnd(int lo, int hi) { return lo + static_cast<int>(esp_random() % (hi - lo + 1)); }

    void Show(lv_obj_t* o, const lv_img_dsc_t* src) {
        if (src) {
            lv_image_set_src(o, src);
            lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
        }
    }

    void Animate(bool speaking, int level) {  // LVGL task, every 100 ms
        if (!mouth_ || !anim_[kMouth1]) return;
        // mouth: closed (own emotion mouth) / half / open by speaker level
        int m = !speaking || level < 8 ? 0 : level < 35 ? 1 : 2;
        if (m != mouth_frame_) {
            mouth_frame_ = m;
            Show(mouth_, m == 0 ? nullptr : anim_[m == 1 ? kMouth1 : kMouth2]);
        }
        // eyes: only on the neutral face (other emotions draw their own eyes)
        if (!eyes_ok_.load()) {
            if (eye_frame_ != -1) { eye_frame_ = -1; Show(eyes_, nullptr); }
            return;
        }
        if (eye_hold_ > 0) {
            if (--eye_hold_ == 0) { eye_frame_ = -1; Show(eyes_, nullptr); eye_next_ = speaking ? Rnd(10, 25) : Rnd(30, 60); }
            return;
        }
        if (--eye_next_ > 0) return;
        int f = kBlink, hold = speaking ? 3 : 2;  // 0.2-0.3 s blink (screen is 5 fps while speaking)
        if (speaking && Rnd(0, 2) > 0) {           // while talking: mostly glances aside
            f = Rnd(0, 1) ? kLookL : kLookR;
            hold = Rnd(6, 12);
        }
        eye_frame_ = f;
        eye_hold_ = hold;
        Show(eyes_, anim_[f]);
    }
public:
#endif

    void ApplyLowCostStyle() {
        DisplayLockGuard lock(this);
        if (top_bar_) lv_obj_set_style_bg_opa(top_bar_, LV_OPA_COVER, 0);
        if (bottom_bar_) lv_obj_set_style_bg_opa(bottom_bar_, LV_OPA_COVER, 0);
        if (chat_message_label_) lv_label_set_long_mode(chat_message_label_, LV_LABEL_LONG_DOT);
    }
    void SetChatMessage(const char* role, const char* content) override {
        SpiLcdDisplay::SetChatMessage(role, content);
        HaMqtt::GetInstance().OnChat(role, content);
    }
};

class CompactWifiBoardLCD : public WifiBoard {
private:
 
    Button boot_button_;
    LcdDisplay* display_;
    PowerSaveTimer* power_save_timer_ = nullptr;
    esp_timer_handle_t day_night_timer_ = nullptr;
    bool bg_applied_ = false;
#ifdef RSA_BIG_UI
    bool rsa_assets_loaded_ = false;

    // rsa v35: heroine emoji + backgrounds live in the assets partition (cbin, mmapped flash,
    // no PSRAM copy). Runs in the main task once the assets partition is mounted.
    // v47: several heroines. Each set is loaded once (dsc structs only, pixels stay in flash)
    // and kept for the whole run, so switching never frees an image LVGL may still draw.
    struct Heroine {
        std::shared_ptr<EmojiCollection> emoji;
        const lv_img_dsc_t* frames[5] = {};
        bool anim = false;
        int mouth_x, mouth_y, eyes_x, eyes_y;
    };
    std::vector<Heroine> heroines_;

    bool LoadHeroine(const char* prefix, int mx, int my, int ex, int ey) {
        auto& assets = Assets::GetInstance();
        void* p = nullptr;
        size_t sz = 0;
        static const char* kNames[] = {
            "neutral", "happy", "laughing", "funny", "sad", "angry", "crying", "loving",
            "embarrassed", "surprised", "shocked", "thinking", "winking", "cool", "relaxed",
            "delicious", "kissy", "confident", "sleepy", "silly", "confused"};
        Heroine h{std::make_shared<EmojiCollection>(), {}, false, mx, my, ex, ey};
        int n = 0;
        for (const char* name : kNames) {
            std::string file = std::string(prefix) + "emo_" + name + ".cbin";
            if (assets.GetAssetData(file, p, sz)) {
                h.emoji->AddEmoji(name, new LvglCBinImage(p));
                n++;
            }
        }
        if (n == 0) return false;
        static const char* kAnim[] = {"mouth_1", "mouth_2", "blink", "look_l", "look_r"};
        static std::vector<std::unique_ptr<LvglCBinImage>> anim_imgs;
        h.anim = true;
        for (int i = 0; i < 5; i++) {
            std::string file = std::string(prefix) + kAnim[i] + ".cbin";
            if (assets.GetAssetData(file, p, sz)) {
                anim_imgs.emplace_back(new LvglCBinImage(p));
                h.frames[i] = anim_imgs.back()->image_dsc();
            } else {
                h.anim = false;
            }
        }
        heroines_.push_back(h);
        ESP_LOGI(TAG, "rsa heroine %d (%s): %d emoji%s", (int)heroines_.size(), prefix, n, h.anim ? ", animated" : "");
        return true;
    }

    void ApplyHeroine(int idx) {  // main task
        if (heroines_.empty()) return;
        idx = std::clamp(idx, 1, (int)heroines_.size());
        auto& h = heroines_[idx - 1];
        auto& tm = LvglThemeManager::GetInstance();
        if (auto t = tm.GetTheme("light")) t->set_emoji_collection(h.emoji);
        if (auto t = tm.GetTheme("dark")) t->set_emoji_collection(h.emoji);
        auto disp = static_cast<HaSpiLcdDisplay*>(display_);
        disp->SetAnimFrames(h.anim ? h.frames : nullptr, h.mouth_x, h.mouth_y, h.eyes_x, h.eyes_y);
        g_rsa_heroine = idx;
        disp->SetEmotion(disp->current_emotion().c_str());
    }

    void LoadRsaAssets() {
        if (rsa_assets_loaded_) return;
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
        {  // v59: startup with the current mic setup went fine
            Settings st("rsa", true);
            if (st.GetInt("mic2_try", 0)) st.SetInt("mic2_try", 0);
        }
#endif
        auto& assets = Assets::GetInstance();
        void* p = nullptr;
        size_t sz = 0;
        if (!assets.GetAssetData("rsa_bg_day.cbin", p, sz)) return;
        auto day = std::make_shared<LvglCBinImage>(p);
        if (!assets.GetAssetData("rsa_bg_night.cbin", p, sz)) return;
        auto night = std::make_shared<LvglCBinImage>(p);
        auto& tm = LvglThemeManager::GetInstance();
        if (auto t = tm.GetTheme("light")) t->set_background_image(day);
        if (auto t = tm.GetTheme("dark")) t->set_background_image(night);
        rsa_assets_loaded_ = true;
        bg_applied_ = false;
        // patch positions inside the 150x150 picture: mouth, eyes
        LoadHeroine("rsa_", 62, 100, 38, 60);     // 1: navy twin tails
        LoadHeroine("rsa_h2_", 62, 96, 28, 64);   // 2: cat ears + glasses
        LoadHeroine("rsa_h3_", 62, 92, 29, 54);   // 3: (c) ZerGint, CC BY-NC 4.0 (v49: smaller)
        LoadHeroine("rsa_h4_", 0, 0, 0, 0);       // 4: Otto neon eyes (txp666, MIT), no patches
        g_rsa_heroine_count = heroines_.size();
        Settings settings("rsa", false);
        ApplyHeroine(settings.GetInt("heroine", 1));
        g_rsa_set_heroine = [](int idx) {
            Application::GetInstance().Schedule([idx]() {
                auto board = static_cast<CompactWifiBoardLCD*>(&Board::GetInstance());
                board->ApplyHeroine(idx);
                Settings settings("rsa", true);
                settings.SetInt("heroine", g_rsa_heroine);
            });
        };
        HaMqtt::GetInstance().RequestRediscover();
        if (auto cur = display_->GetTheme()) display_->SetTheme(cur);
    }
#endif

    // rsa: meadow background, light theme by day (07-20), dark theme by night
    void InitializeMeadowBackground() {
#ifdef RSA_MEADOW
        auto& tm = LvglThemeManager::GetInstance();
        auto day = std::make_shared<StaticRgb565Image>(kBgDay, 160, 128);
        auto night = std::make_shared<StaticRgb565Image>(kBgNight, 160, 128);
        if (auto t = tm.GetTheme("light")) t->set_background_image(day);
        if (auto t = tm.GetTheme("dark")) t->set_background_image(night);
#endif
        // NOTE: do not call SetTheme() here - the UI is not set up yet (v9 crash).

        esp_timer_create_args_t args = {};
        args.callback = [](void* arg) {
            auto self = static_cast<CompactWifiBoardLCD*>(arg);
#ifdef RSA_BIG_UI
            if (!self->rsa_assets_loaded_) {
                Application::GetInstance().Schedule([self]() { self->LoadRsaAssets(); });
            }
#endif
            time_t now = time(nullptr);
            struct tm lt;
            localtime_r(&now, &lt);
            if (lt.tm_year < 2025 - 1900) {
                return;  // time not synced yet
            }
            // v71/v77: day / night volume; with night mode off the day volume always applies
            RsaApplyPeriodVolume();
            const bool is_day = RsaPrefs::IsDay(lt.tm_hour);
            const char* want = is_day ? "light" : "dark";
            auto current = self->display_->GetTheme();
            if (self->bg_applied_ && current && current->name() == want) {
                return;
            }
            self->bg_applied_ = true;
            Application::GetInstance().Schedule([self, want]() {
                auto theme = LvglThemeManager::GetInstance().GetTheme(want);
                if (theme) {
                    self->display_->SetTheme(theme);
                }
            });
        };
        args.arg = this;
        args.name = "day_night";
        esp_timer_create(&args, &day_night_timer_);
        esp_timer_start_periodic(day_night_timer_, 10 * 1000 * 1000);
    }

    // rsa: screen dims after 30 s idle, backlight off after 120 s idle
    void InitializePowerSaveTimer() {
        power_save_timer_ = new PowerSaveTimer(-1, RsaPrefs::dim_s, RsaPrefs::off_s);
        power_save_timer_->OnEnterSleepMode([this]() {
            GetDisplay()->SetPowerSaveMode(true);
            GetBacklight()->SetBrightness(10);
        });
        power_save_timer_->OnExitSleepMode([this]() {
            GetDisplay()->SetPowerSaveMode(false);
            GetBacklight()->RestoreBrightness();
        });
        power_save_timer_->OnShutdownRequest([this]() {
            GetBacklight()->SetBrightness(0);
        });
        power_save_timer_->SetEnabled(true);
    }

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeLcdDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;
        // 液晶屏控制IO初始化
        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
#ifdef CONFIG_LCD_ILI9341_320X240_RSA
        {   // v48: 40 or 80 MHz (the S3 divides 80 MHz by a whole number), chosen in the web UI
            Settings settings("rsa", false);
            const int mhz = settings.GetInt("lcd_mhz", 40) >= 80 ? 80 : 40;
            io_config.pclk_hz = mhz * 1000 * 1000;
            ESP_LOGI(TAG, "LCD SPI %d MHz", mhz);
        }
#else
        io_config.pclk_hz = 40 * 1000 * 1000;
#endif
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        // 初始化液晶屏驱动芯片
        ESP_LOGD(TAG, "Install LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
#if defined(LCD_TYPE_ILI9341_SERIAL)
        ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(panel_io, &panel_config, &panel));
#elif defined(LCD_TYPE_GC9A01_SERIAL)
        ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(panel_io, &panel_config, &panel));
        gc9a01_vendor_config_t gc9107_vendor_config = {
            .init_cmds = gc9107_lcd_init_cmds,
            .init_cmds_size = sizeof(gc9107_lcd_init_cmds) / sizeof(gc9a01_lcd_init_cmd_t),
        };        
#else
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));
#endif
        
        esp_lcd_panel_reset(panel);

        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);
#ifdef CONFIG_LCD_ST7735_128X160
        // rsa v15: native ST7735S frame-rate / power / VCOM / gamma tables.
        // The ST7789 driver leaves these at power-on defaults -> washed-out picture.
        {
            struct Cmd { uint8_t cmd; uint8_t data[16]; uint8_t len; };
            static const Cmd kSt7735Init[] = {
                {0xB1, {0x01, 0x2C, 0x2D}, 3},                    // FRMCTR1
                {0xB2, {0x01, 0x2C, 0x2D}, 3},                    // FRMCTR2
                {0xB3, {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D}, 6},  // FRMCTR3
                {0xB4, {0x07}, 1},                                // INVCTR
                {0xC0, {0xA2, 0x02, 0x84}, 3},                    // PWCTR1
                {0xC1, {0xC5}, 1},                                // PWCTR2
                {0xC2, {0x0A, 0x00}, 2},                          // PWCTR3
                {0xC3, {0x8A, 0x2A}, 2},                          // PWCTR4
                {0xC4, {0x8A, 0xEE}, 2},                          // PWCTR5
                {0xC5, {0x0E}, 1},                                // VMCTR1 (VCOM)
                {0xE0, {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                        0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10}, 16},  // GMCTRP1
                {0xE1, {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                        0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10}, 16},  // GMCTRN1
                {0x13, {0}, 0},                                   // NORON
            };
            for (const auto& c : kSt7735Init) {
                esp_lcd_panel_io_tx_param(panel_io, c.cmd, c.len ? c.data : nullptr, c.len);
            }
            RsaLcd::Attach(panel_io);  // v16: saved VCOM / gamma, tunable from HA
            RsaLcd::AttachPanel(panel);  // v18: software contrast
        }
#endif
#ifdef CONFIG_LCD_ILI9341_320X240_RSA
        RsaLcd::Attach(panel_io, true);  // v37: gamma presets / VCOM offset, tunable from web + HA
        // v38: no software contrast on 320x240 - the per-pixel LUT stole CPU from wake word
#endif
#ifdef  LCD_TYPE_GC9A01_SERIAL
        panel_config.vendor_config = &gc9107_vendor_config;
#endif
        display_ = new HaSpiLcdDisplay(panel_io, panel,
                                    DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            if (power_save_timer_) {
                power_save_timer_->WakeUp();
            }
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
        // rsa: long press BOOT (~2 s) at any time -> Wi-Fi / settings portal
        boot_button_.OnLongPress([this]() {
            if (power_save_timer_) {
                power_save_timer_->WakeUp();
            }
            RsaWeb::GetInstance().Stop();  // the portal needs port 80
            EnterWifiConfigMode();
        });
    }

    // 物联网初始化，添加对 AI 可见设备
    void InitializeTools() {
        static LampController lamp(LAMP_GPIO);
        RegisterFeatureTools();  // v23: timer, reminders, news, currency, Wake-on-LAN, EQ
    }

public:
    CompactWifiBoardLCD() :
        boot_button_(BOOT_BUTTON_GPIO) {
        RsaWeb::InstallLogHook();
        RsaPrefs::Load();
        RsaPrefs::apply_period = RsaApplyPeriodVolume;  // v77
        RsaStaticIp::Install();
        InitializeSpi();
        InitializeLcdDisplay();
        InitializeButtons();
        InitializeTools();
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            GetBacklight()->RestoreBrightness();
            InitializePowerSaveTimer();
        }
        InitializeMeadowBackground();
        g_rsa_wake = []() {
            Application::GetInstance().Schedule([]() {
                static_cast<CompactWifiBoardLCD&>(Board::GetInstance()).WakeScreen();
            });
        };
        HaMqtt::GetInstance().Start();
        
    }

    void WakeScreen() {
        if (power_save_timer_) power_save_timer_->WakeUp();
    }

    virtual void SetPowerSaveLevel(PowerSaveLevel level) override {
        if (level != PowerSaveLevel::LOW_POWER && power_save_timer_) {
            power_save_timer_->WakeUp();
        }
        WifiBoard::SetPowerSaveLevel(level);
    }

    virtual Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    virtual AudioCodec* GetAudioCodec() override {
#if defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
        // rsa v55: ES8311 + ES7210 AEC board, same gain / meters / EQ wrapper.
        // v56: probe the chips first; if they do not answer, run without sound and say why
        // on the screen instead of crashing in the codec driver (boot loop).
        static AudioCodec* codec = [this]() -> AudioCodec* {
            std::string err;
            uint8_t es7210_addr = 0;  // 8-bit form, as esp_codec_dev expects
            i2c_master_bus_handle_t bus = nullptr;
            i2c_master_bus_config_t cfg = {};
            cfg.i2c_port = I2C_NUM_0;
            cfg.sda_io_num = AUDIO_CODEC_I2C_SDA_PIN;
            cfg.scl_io_num = AUDIO_CODEC_I2C_SCL_PIN;
            cfg.clk_source = I2C_CLK_SRC_DEFAULT;
            cfg.glitch_ignore_cnt = 7;
            cfg.flags.enable_internal_pullup = 1;
            esp_err_t e = i2c_new_master_bus(&cfg, &bus);
            if (e != ESP_OK) {
                err = std::string("I2C bus: ") + esp_err_to_name(e);
            } else {
                std::string found;
                for (uint8_t a = 0x08; a < 0x78; a++) {
                    if (i2c_master_probe(bus, a, 20) == ESP_OK) {
                        char b[8];
                        snprintf(b, sizeof(b), " 0x%02X", a);
                        found += b;
                    }
                }
                ESP_LOGI(TAG, "rsa: I2C scan (SDA %d, SCL %d):%s", AUDIO_CODEC_I2C_SDA_PIN,
                         AUDIO_CODEC_I2C_SCL_PIN, found.empty() ? " nothing" : found.c_str());
                const bool dac = i2c_master_probe(bus, AUDIO_CODEC_ES8311_ADDR >> 1, 50) == ESP_OK;
                // v57: ES7210 address depends on its AD0/AD1 straps (0x40..0x43, 7-bit);
                // the "AEC CODEC AUDIO V1.1.0" board answers on 0x41.
                for (uint8_t a = 0x40; a <= 0x43 && !es7210_addr; a++) {
                    if (i2c_master_probe(bus, a, 50) == ESP_OK) es7210_addr = a << 1;
                }
                if (!dac || !es7210_addr) {
                    err = std::string("Кодек не знайдено: ") + (dac ? "" : "ES8311(0x18) ") +
                          (es7210_addr ? "" : "ES7210(0x40-43) ") + "I2C:" + (found.empty() ? " нічого" : found);
                }
            }
            if (!err.empty()) {
                ESP_LOGE(TAG, "rsa: %s", err.c_str());
                g_rsa_codec_ok = false;
                if (display_) display_->SetChatMessage("system", err.c_str());
                static DummyAudioCodec dummy(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE);
                return &dummy;
            }
            ESP_LOGI(TAG, "rsa: ES8311 0x18 + ES7210 0x%02X found, starting codec", es7210_addr >> 1);
            static RsaSimplexCodec audio_codec(bus, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
                AUDIO_I2S_GPIO_MCLK, AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT,
                AUDIO_I2S_GPIO_DIN, AUDIO_CODEC_PA_PIN, AUDIO_CODEC_ES8311_ADDR, es7210_addr,
                AUDIO_INPUT_REFERENCE,
                // v58: physical MIC3 is the playback reference at 0 dB (as on Lichuang szpi).
                // v59: mic hardware gain raised 28 -> 34.5 dB (ES7210 max 37.5).
                34.5f, 2, 0.0f);
            {
                // v59: second mic. Guard: if the last boot with it never got past startup
                // (flag not cleared by LoadRsaAssets ~10 s in), fall back to one mic.
                Settings st("rsa", true);
                bool mic2 = st.GetInt("mic2", 1) != 0;
                if (mic2 && st.GetInt("mic2_try", 0)) {
                    ESP_LOGE(TAG, "rsa: last boot with 2 mics did not finish, using 1 mic");
                    st.SetInt("mic2", 0);
                    mic2 = false;
                }
                st.SetInt("mic2_try", mic2 ? 1 : 0);
                if (mic2) audio_codec.EnableSecondMic();
                ESP_LOGI(TAG, "rsa: mics: %d, input channels: %d", mic2 ? 2 : 1,
                         audio_codec.input_channels());
            }
            audio_codec.LoadMicGain();
            audio_codec.LoadEq();
            ESP_LOGI(TAG, "rsa: codec ready");
            return &audio_codec;
        }();
        return codec;
#elif defined(AUDIO_I2S_METHOD_SIMPLEX)
        // rsa: codec with mic gain + level meters
        static RsaSimplexCodec audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        static bool gain_loaded = false;
        if (!gain_loaded) {
            gain_loaded = true;
            audio_codec.LoadMicGain();
            audio_codec.LoadEq();
        }
#else
        static NoAudioCodecDuplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN);
#endif
#if !defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
        return &audio_codec;
#endif
    }

    virtual Display* GetDisplay() override {
        return display_;
    }

    virtual Backlight* GetBacklight() override {
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
            return &backlight;
        }
        return nullptr;
    }
};

DECLARE_BOARD(CompactWifiBoardLCD);
