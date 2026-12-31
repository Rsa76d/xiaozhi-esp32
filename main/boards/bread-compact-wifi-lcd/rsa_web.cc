// rsa: local web interface for the XiaoZhi speaker (status, controls, settings, OTA, log)
#include "rsa_web.h"
#include <vector>
#include <map>

#include "application.h"
#include "board.h"
#include "config.h"
#include "display.h"
#include "rsa_codec.h"
#include "rsa_lcd.h"
#include "rsa_heroine.h"
#include "rsa_prefs.h"
#include "rsa_static_ip.h"
#include "feat_web.h"
#include "feat_timer.h"
#include "engines/rsa_afe_hooks.h"
#include "settings.h"
#include "wifi_board.h"

#include <cJSON.h>
#include <lvgl.h>
#include <esp_app_desc.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <wifi_manager.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

#define TAG "RsaWeb"

extern const char kRsaWebPage[];

namespace {

// ---------------------------------------------------------------- log ring
constexpr size_t kLogSize = 16 * 1024;
char* g_log = nullptr;
size_t g_log_total = 0;  // bytes ever written
portMUX_TYPE g_log_mux = portMUX_INITIALIZER_UNLOCKED;
vprintf_like_t g_prev_vprintf = nullptr;

int LogVprintf(const char* fmt, va_list args) {
    if (g_log) {
        char line[128];
        va_list copy;
        va_copy(copy, args);
        int n = vsnprintf(line, sizeof(line), fmt, copy);
        va_end(copy);
        if (n > 0) {
            n = std::min<int>(n, sizeof(line) - 1);
            portENTER_CRITICAL_SAFE(&g_log_mux);
            for (int i = 0; i < n; i++) {
                g_log[(g_log_total + i) % kLogSize] = line[i];
            }
            g_log_total += n;
            portEXIT_CRITICAL_SAFE(&g_log_mux);
        }
    }
    return g_prev_vprintf ? g_prev_vprintf(fmt, args) : vprintf(fmt, args);
}

// ---------------------------------------------------------------- helpers
RsaSimplexCodec* RsaCodec() {
#if defined(AUDIO_I2S_METHOD_SIMPLEX) || defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
    return g_rsa_codec_ok ? static_cast<RsaSimplexCodec*>(Board::GetInstance().GetAudioCodec()) : nullptr;
#else
    return nullptr;
#endif
}

std::string WebPassword() {
    Settings s("rsa", false);
    return s.GetString("web_pass", "robik");
}

bool CheckPass(httpd_req_t* req) {
    char buf[72] = {};
    if (httpd_req_get_hdr_value_str(req, "X-Pass", buf, sizeof(buf)) == ESP_OK && WebPassword() == buf) {
        return true;
    }
    httpd_resp_set_status(req, "403 Forbidden");
    httpd_resp_sendstr(req, "Невірний пароль");
    return false;
}

int QueryInt(httpd_req_t* req, const char* key, int def) {
    char q[160], v[16];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK &&
        httpd_query_key_value(q, key, v, sizeof(v)) == ESP_OK) {
        return atoi(v);
    }
    return def;
}

bool QueryStr(httpd_req_t* req, const char* key, char* out, size_t len) {
    char q[160];
    return httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK &&
           httpd_query_key_value(q, key, out, len) == ESP_OK;
}

// Read a small urlencoded body (max 1 KB).
std::string ReadBody(httpd_req_t* req) {
    std::string body;
    if (req->content_len > 1024) {
        return body;
    }
    body.resize(req->content_len);
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, body.data() + got, req->content_len - got);
        if (r <= 0) {
            return "";
        }
        got += r;
    }
    return body;
}

std::string FormValue(const std::string& body, const char* key) {
    char out[96] = {};
    if (httpd_query_key_value(body.c_str(), key, out, sizeof(out)) != ESP_OK) {
        return "";
    }
    // decode %XX and '+'
    std::string s;
    for (size_t i = 0; out[i]; i++) {
        if (out[i] == '+') {
            s += ' ';
        } else if (out[i] == '%' && out[i + 1] && out[i + 2]) {
            char hex[3] = {out[i + 1], out[i + 2], 0};
            s += static_cast<char>(strtol(hex, nullptr, 16));
            i += 2;
        } else {
            s += out[i];
        }
    }
    return s;
}

esp_err_t SendJson(httpd_req_t* req, cJSON* json) {
    char* str = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, str ? str : "{}");
    cJSON_free(str);
    return err;
}

const char* StateName(DeviceState s) {
    switch (s) {
        case kDeviceStateStarting: return "запуск";
        case kDeviceStateWifiConfiguring: return "налаштування Wi-Fi";
        case kDeviceStateIdle: return "очікування";
        case kDeviceStateConnecting: return "з'єднання";
        case kDeviceStateListening: return "слухає";
        case kDeviceStateSpeaking: return "говорить";
        case kDeviceStateNotifying: return "сповіщення";
        case kDeviceStateUpgrading: return "оновлення";
        case kDeviceStateActivating: return "активація";
        default: return "інше";
    }
}

void RebootLater() {
    xTaskCreate([](void*) {
        vTaskDelay(pdMS_TO_TICKS(800));
        esp_restart();
    }, "rsa_reboot", 2048, nullptr, 5, nullptr);
}

// ---------------------------------------------------------------- handlers
esp_err_t PageGet(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_sendstr(req, kRsaWebPage);
}

static int g_rsa_lcd_mhz_set = 0;

esp_err_t StatusGet(httpd_req_t* req) {
    auto& app = Application::GetInstance();
    auto& board = Board::GetInstance();
    auto& wifi = WifiManager::GetInstance();
    cJSON* j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(j, "state", StateName(app.GetDeviceState()));
    cJSON_AddStringToObject(j, "ssid", wifi.GetSsid().c_str());
    cJSON_AddStringToObject(j, "ip", wifi.GetIpAddress().c_str());
    cJSON_AddNumberToObject(j, "rssi", wifi.GetRssi());
    cJSON_AddNumberToObject(j, "uptime", esp_timer_get_time() / 1000000);
    cJSON_AddNumberToObject(j, "heap", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    cJSON_AddNumberToObject(j, "psram", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    // v67: lowest free internal RAM since boot and the largest free block right now
    cJSON_AddNumberToObject(j, "heap_min", heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    cJSON_AddNumberToObject(j, "heap_blk", heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    if (auto codec = board.GetAudioCodec()) {
        cJSON_AddNumberToObject(j, "volume", codec->output_volume());
    }
    if (auto bl = board.GetBacklight()) {
        cJSON_AddNumberToObject(j, "brightness", bl->brightness());
    }
    if (auto codec = RsaCodec()) {
        cJSON_AddNumberToObject(j, "mic_gain", codec->mic_gain_db());
        cJSON_AddNumberToObject(j, "hpf", codec->hpf_hz());
        cJSON_AddNumberToObject(j, "mic_level", RsaSimplexCodec::in_level.load());
        cJSON_AddNumberToObject(j, "spk_level", RsaSimplexCodec::out_level.load());
    }
#ifdef CONFIG_LCD_ILI9341_320X240_RSA
    {   // read NVS once (flash reads pause both cores, see v24)
        static int mhz = 0;
        if (!mhz) { Settings s("rsa", false); mhz = s.GetInt("lcd_mhz", 40) >= 80 ? 80 : 40; }
        cJSON_AddNumberToObject(j, "lcd_mhz", g_rsa_lcd_mhz_set ? g_rsa_lcd_mhz_set : mhz);
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
        {
            Settings s2("rsa", false);
            cJSON_AddNumberToObject(j, "mic2", s2.GetInt("mic2", 1));
        }
#endif
    }
#endif
    if (g_rsa_heroine_count > 0) {
        cJSON_AddNumberToObject(j, "heroine", g_rsa_heroine);
        cJSON* names = cJSON_AddArrayToObject(j, "heroine_names");
        for (int i = 0; i < g_rsa_heroine_count; i++) cJSON_AddItemToArray(names, cJSON_CreateString(kRsaHeroineNames[i]));
    }
    if (RsaLcd::available()) {
        cJSON_AddNumberToObject(j, "vcom", RsaLcd::vcom());
        cJSON_AddNumberToObject(j, "gamma", RsaLcd::gamma());
        cJSON_AddNumberToObject(j, "gamma_max", RsaLcd::gamma_max());
        if (RsaLcd::contrast_available()) {
            cJSON_AddNumberToObject(j, "contrast", RsaLcd::contrast());
        }
    }
    cJSON_AddNumberToObject(j, "day_from", RsaPrefs::day_from);
    cJSON_AddNumberToObject(j, "night_on", RsaPrefs::night_on.load());
    cJSON_AddNumberToObject(j, "night_from", RsaPrefs::night_from.load());
    cJSON_AddNumberToObject(j, "night_to", RsaPrefs::night_to.load());
    cJSON_AddNumberToObject(j, "vday", RsaPrefs::vol_day.load());
    cJSON_AddNumberToObject(j, "vnight", RsaPrefs::vol_night.load());
    cJSON_AddNumberToObject(j, "night_now", RsaPrefs::night_active.load());
    cJSON_AddNumberToObject(j, "day_to", RsaPrefs::day_to);
    cJSON_AddNumberToObject(j, "dim_s", RsaPrefs::dim_s);
    cJSON_AddNumberToObject(j, "off_s", RsaPrefs::off_s);
    cJSON_AddNumberToObject(j, "wake_mode", RsaPrefs::wake_mode);
    cJSON_AddNumberToObject(j, "mic_ns", RsaPrefs::mic_ns);
    cJSON_AddNumberToObject(j, "mic_agc", RsaPrefs::mic_agc);
    cJSON_AddNumberToObject(j, "wake_thr", RsaPrefs::wake_thr);
    cJSON_AddNumberToObject(j, "buf", RsaAudio::prebuffer_ms.load());
    cJSON_AddNumberToObject(j, "duck", RsaAudio::duck_db.load());
    cJSON_AddNumberToObject(j, "aec", RsaAudio::aec_mode.load());
    cJSON_AddNumberToObject(j, "barge", RsaAudio::barge_in.load());
    cJSON_AddNumberToObject(j, "gap_net", RsaAudio::underrun_net.load());
    cJSON_AddBoolToObject(j, "wk_on", RsaWakeStats::wakenet_on.load());
    cJSON_AddNumberToObject(j, "wk_frames", RsaWakeStats::frames.load());
    {  // v69: frame rate measured here over >= 2 s (page-side timing jittered: 1097/s etc.)
        static uint32_t f0 = 0;
        static int64_t t0 = 0;
        static int fps = -1;
        const uint32_t f = RsaWakeStats::frames.load();
        const int64_t t = esp_timer_get_time();
        if (t0 == 0) {
            f0 = f;
            t0 = t;
        } else if (t - t0 >= 2000000) {
            fps = static_cast<int>((f - f0) * 1000000LL / (t - t0));
            f0 = f;
            t0 = t;
        }
        cJSON_AddNumberToObject(j, "wk_fps", fps);
    }
    cJSON_AddNumberToObject(j, "wk_speech", RsaWakeStats::speech.load());
    cJSON_AddNumberToObject(j, "wk_det", RsaWakeStats::detections.load());
    cJSON_AddNumberToObject(j, "gap_cpu", RsaAudio::underrun_cpu.load());
    cJSON_AddStringToObject(j, "timer", CountdownTimer::GetInstance().FormatRemaining().c_str());
    // v24: NVS (flash) is read only for the first, full request - flash reads pause both
    // CPU caches and could make the speech stutter while the page polls.
    if (QueryInt(req, "full", 0)) {
        Settings m("ha_mqtt", false);
        cJSON_AddBoolToObject(j, "mqtt_enabled", m.GetBool("enabled", false));
        cJSON_AddStringToObject(j, "mqtt_host", m.GetString("host").c_str());
        cJSON_AddNumberToObject(j, "mqtt_port", m.GetInt("port", 1883));
        cJSON_AddStringToObject(j, "mqtt_user", m.GetString("user").c_str());
        Settings n("rsa_net", false);
        cJSON_AddBoolToObject(j, "sip_en", n.GetBool("en", false));
        cJSON_AddStringToObject(j, "sip_ip", n.GetString("ip").c_str());
        cJSON_AddStringToObject(j, "sip_mask", n.GetString("mask", "255.255.255.0").c_str());
        cJSON_AddStringToObject(j, "sip_gw", n.GetString("gw").c_str());
        cJSON_AddStringToObject(j, "sip_dns", n.GetString("dns").c_str());
    }
    return SendJson(req, j);
}

// POST /api/net (X-Pass), body: en=1&ip=..&mask=..&gw=..&dns=..
esp_err_t NetPost(httpd_req_t* req) {
    if (!CheckPass(req)) return ESP_OK;
    std::string body = ReadBody(req);
    bool en = FormValue(body, "en") == "1";
    std::string ip = FormValue(body, "ip"), mask = FormValue(body, "mask"), gw = FormValue(body, "gw"),
                dns = FormValue(body, "dns");
    if (en && (!RsaStaticIp::Valid(ip) || !RsaStaticIp::Valid(mask) || !RsaStaticIp::Valid(gw) ||
               (!dns.empty() && !RsaStaticIp::Valid(dns)))) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Невірна адреса");
    }
    Settings n("rsa_net", true);
    n.SetBool("en", en);
    n.SetString("ip", ip);
    n.SetString("mask", mask);
    n.SetString("gw", gw);
    n.SetString("dns", dns);
    httpd_resp_sendstr(req, "Збережено, перезавантаження…");
    RebootLater();
    return ESP_OK;
}

// v50: GET /api/cpu - per-core load and the busiest tasks since the previous request
esp_err_t CpuGet(httpd_req_t* req) {
    // Keyed by xTaskNumber: unique per created task, so duplicate names
    // (two mqtt_task) and tasks recreated on reconnect never mix counters.
    static std::map<UBaseType_t, uint32_t> prev;
    static int64_t prev_us = 0;
    UBaseType_t n = uxTaskGetNumberOfTasks() + 4;
    std::vector<TaskStatus_t> st(n);
    uint32_t total = 0;
    n = uxTaskGetSystemState(st.data(), n, &total);
    const int64_t now = esp_timer_get_time();
    const double elapsed = prev_us ? (double)(now - prev_us) : 0;
    struct Row { std::string name; double pct; int core; uint32_t stack; };
    std::vector<Row> rows;
    double idle[2] = {0, 0};
    std::map<UBaseType_t, uint32_t> cur;
    for (UBaseType_t i = 0; i < n; i++) {
        const UBaseType_t id = st[i].xTaskNumber;
        const uint32_t cnt = st[i].ulRunTimeCounter;
        cur[id] = cnt;
        auto it = prev.find(id);
        if (elapsed <= 0 || it == prev.end() || cnt < it->second) continue;
        const double pct = std::min((cnt - it->second) * 100.0 / elapsed, 100.0);
        const BaseType_t core = xTaskGetCoreID(st[i].xHandle);
        std::string name = st[i].pcTaskName;
        if (name.rfind("IDLE", 0) == 0 && core >= 0 && core < 2) {
            idle[core] += pct;
            continue;
        }
        rows.push_back({name, pct, core == tskNO_AFFINITY ? -1 : (int)core, st[i].usStackHighWaterMark});
    }
    prev.swap(cur);
    prev_us = now;
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.pct > b.pct; });
    cJSON* j = cJSON_CreateObject();
    if (elapsed > 0) {
        cJSON_AddNumberToObject(j, "core0", std::clamp(100.0 - idle[0], 0.0, 100.0));
        cJSON_AddNumberToObject(j, "core1", std::clamp(100.0 - idle[1], 0.0, 100.0));
    }
    cJSON* arr = cJSON_AddArrayToObject(j, "tasks");
    for (size_t i = 0; i < rows.size() && i < 14; i++) {
        cJSON* t = cJSON_CreateObject();
        cJSON_AddStringToObject(t, "n", rows[i].name.c_str());
        cJSON_AddNumberToObject(t, "p", (int)(rows[i].pct * 10) / 10.0);
        cJSON_AddNumberToObject(t, "c", rows[i].core);
        cJSON_AddNumberToObject(t, "s", rows[i].stack);
        cJSON_AddItemToArray(arr, t);
    }
    char* out = cJSON_PrintUnformatted(j);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, out);
    cJSON_free(out);
    cJSON_Delete(j);
    return ESP_OK;
}

// POST /api/set?k=volume&v=50
esp_err_t SetPost(httpd_req_t* req) {
    char k[16] = {};
    if (!QueryStr(req, "k", k, sizeof(k))) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "k");
    }
    std::string key = k;
    int v = QueryInt(req, "v", 0);
    auto& app = Application::GetInstance();
    if (key == "volume") {
        v = std::clamp(v, 0, 100);
        app.Schedule([v]() {
            if (auto c = Board::GetInstance().GetAudioCodec()) c->SetOutputVolume(v);
        });
    } else if (key == "brightness") {
        v = std::clamp(v, 0, 100);
        app.Schedule([v]() {
            if (auto b = Board::GetInstance().GetBacklight()) b->SetBrightness(v, true);
        });
    } else if (key == "mic_gain") {
        v = std::clamp(v, 0, RsaSimplexCodec::kMaxMicGainDb);
        app.Schedule([v]() {
            if (auto c = RsaCodec()) c->SetMicGainDb(v);
        });
    } else if (key == "vcom" || key == "gamma") {
        bool is_vcom = key == "vcom";
        app.Schedule([is_vcom, v]() {
            DisplayLockGuard lock(Board::GetInstance().GetDisplay());
            if (is_vcom) {
                RsaLcd::SetVcom(v);
            } else {
                RsaLcd::SetGamma(v);
            }
        });
    } else if (key == "contrast") {
        v = std::clamp(v, 0, 100);
        app.Schedule([v]() {
            DisplayLockGuard lock(Board::GetInstance().GetDisplay());
            RsaLcd::SetContrast(v);
            lv_obj_invalidate(lv_screen_active());
            lv_obj_invalidate(lv_layer_top());
        });
    } else if (key == "lcd_mhz") {
        Settings s("rsa", true);
        s.SetInt("lcd_mhz", v >= 80 ? 80 : 40);  // applied at the next boot
        g_rsa_lcd_mhz_set = v >= 80 ? 80 : 40;
    } else if (key == "mic2") {
        Settings s("rsa", true);
        s.SetInt("mic2", v ? 1 : 0);  // applied at the next boot
        s.SetInt("mic2_try", 0);
    } else if (key == "heroine") {
        if (g_rsa_set_heroine) g_rsa_set_heroine(v);
    } else if (key == "night_on" || key == "night_from" || key == "night_to") {
        RsaPrefs::SetNight(key.c_str(), v);
    } else if (key == "vday") {
        RsaPrefs::SetNight("vol_day", v);
    } else if (key == "vnight") {
        RsaPrefs::SetNight("vol_night", v);
    } else if (key == "hpf") {
        if (auto codec = RsaCodec()) codec->SetHpfHz(v);
    } else if (key == "aec") {
        RsaPrefs::SetAecMode(v);
    } else if (key == "duck") {
        RsaPrefs::SetDuckDb(v);
    } else if (key == "buf") {
        RsaPrefs::SetBufferMs(v);
    } else if (key == "barge") {
        RsaPrefs::SetBargeIn(v != 0);
    } else if (key == "gapreset") {
        RsaAudio::underrun_net = 0;
        RsaAudio::underrun_cpu = 0;
    } else if (key == "ns") {
        RsaPrefs::SetNs(v != 0);
    } else if (key == "agc") {
        RsaPrefs::SetAgc(v != 0);
    } else if (key == "thr") {
        RsaPrefs::SetWakeThr(v);
    } else if (key == "wake") {
        app.Schedule([]() {
            auto& a = Application::GetInstance();
            if (a.GetDeviceState() == kDeviceStateIdle) a.ToggleChatState();
        });
    } else {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "unknown key");
    }
    return httpd_resp_sendstr(req, "ok");
}

// POST /api/prefs?day_from=7&day_to=20&dim=30&off=120&wake=95
esp_err_t PrefsPost(httpd_req_t* req) {
    RsaPrefs::Save(QueryInt(req, "day_from", RsaPrefs::day_from), QueryInt(req, "day_to", RsaPrefs::day_to),
                   QueryInt(req, "dim", RsaPrefs::dim_s), QueryInt(req, "off", RsaPrefs::off_s),
                   QueryInt(req, "wake", RsaPrefs::wake_mode));
    return httpd_resp_sendstr(req, "ok");
}

// POST /api/mqtt (X-Pass), body: enabled=1&host=..&port=..&user=..&pass=..
esp_err_t MqttPost(httpd_req_t* req) {
    if (!CheckPass(req)) return ESP_OK;
    std::string body = ReadBody(req);
    Settings m("ha_mqtt", true);
    m.SetBool("enabled", FormValue(body, "enabled") == "1");
    m.SetString("host", FormValue(body, "host"));
    int port = atoi(FormValue(body, "port").c_str());
    m.SetInt("port", port > 0 && port < 65536 ? port : 1883);
    m.SetString("user", FormValue(body, "user"));
    std::string pass = FormValue(body, "pass");
    if (!pass.empty()) {
        m.SetString("password", pass);
    }
    httpd_resp_sendstr(req, "Збережено, перезавантаження…");
    RebootLater();
    return ESP_OK;
}

// POST /api/pass (X-Pass = old), body: new=...
esp_err_t PassPost(httpd_req_t* req) {
    if (!CheckPass(req)) return ESP_OK;
    std::string np = FormValue(ReadBody(req), "new");
    if (np.size() < 4) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "min 4");
    }
    Settings s("rsa", true);
    s.SetString("web_pass", np);
    return httpd_resp_sendstr(req, "Пароль змінено");
}

esp_err_t RebootPost(httpd_req_t* req) {
    httpd_resp_sendstr(req, "Перезавантаження…");
    RebootLater();
    return ESP_OK;
}

esp_err_t PortalPost(httpd_req_t* req) {
    httpd_resp_sendstr(req, "Запускаю точку доступу…");
    xTaskCreate([](void*) {
        vTaskDelay(pdMS_TO_TICKS(500));
        RsaWeb::GetInstance().Stop();
        static_cast<WifiBoard&>(Board::GetInstance()).EnterWifiConfigMode();
        vTaskDelete(nullptr);
    }, "rsa_portal", 4096, nullptr, 3, nullptr);
    return ESP_OK;
}

// GET /api/log?from=N -> text, header X-Next
esp_err_t LogGet(httpd_req_t* req) {
    if (!g_log) {
        return httpd_resp_sendstr(req, "");
    }
    size_t from = static_cast<size_t>(std::max(0, QueryInt(req, "from", 0)));
    std::string out;
    portENTER_CRITICAL(&g_log_mux);
    size_t total = g_log_total;
    size_t start = total > kLogSize ? total - kLogSize : 0;
    if (from < start || from > total) from = start;
    size_t n = std::min<size_t>(total - from, 8192);
    portEXIT_CRITICAL(&g_log_mux);
    out.resize(n);
    for (size_t i = 0; i < n; i++) {
        out[i] = g_log[(from + i) % kLogSize];
    }
    char next[16];
    snprintf(next, sizeof(next), "%u", static_cast<unsigned>(from + n));
    httpd_resp_set_hdr(req, "X-Next", next);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_send(req, out.data(), out.size());
}

// POST /api/ota (X-Pass), body: raw app .bin
esp_err_t OtaPost(httpd_req_t* req) {
    if (!CheckPass(req)) return ESP_OK;
    const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
    if (!part || req->content_len < 0x10000 || req->content_len > part->size) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Невірний розмір файлу");
    }
    ESP_LOGI(TAG, "OTA %u bytes -> %s", (unsigned)req->content_len, part->label);
    // Same preparation as Application::UpgradeFirmware: audio off, Wi-Fi at full power.
    auto& app = Application::GetInstance();
    app.Schedule([]() {
        auto& board = Board::GetInstance();
        board.SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
        Application::GetInstance().GetAudioService().Stop();
        if (auto d = board.GetDisplay()) d->SetChatMessage("system", "Оновлення 0%");
    });
    vTaskDelay(pdMS_TO_TICKS(1500));
    auto restore = []() {
        Application::GetInstance().Schedule([]() {
            auto& board = Board::GetInstance();
            Application::GetInstance().GetAudioService().Start();
            board.SetPowerSaveLevel(PowerSaveLevel::LOW_POWER);
            if (auto d = board.GetDisplay()) d->SetChatMessage("system", "Оновлення не вдалося");
        });
    };
    esp_ota_handle_t ota = 0;
    if (esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) {
        restore();
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "ota_begin");
    }
    char* buf = static_cast<char*>(malloc(4096));
    size_t left = req->content_len;
    bool ok = buf != nullptr;
    bool checked = false;
    int last_pct = 0;
    int timeouts = 0;
    while (ok && left > 0) {
        int r = httpd_req_recv(req, buf, std::min<size_t>(left, 4096));
        if (r == HTTPD_SOCK_ERR_TIMEOUT) {
            if (++timeouts > 3) { ok = false; break; }
            continue;
        }
        if (r <= 0) { ok = false; break; }
        timeouts = 0;
        if (!checked) {
            checked = true;
            if (static_cast<uint8_t>(buf[0]) != 0xE9) {  // not an app image
                ok = false;
                break;
            }
        }
        if (esp_ota_write(ota, buf, r) != ESP_OK) { ok = false; break; }
        left -= r;
        int pct = static_cast<int>(100 - left * 100 / req->content_len);
        if (pct >= last_pct + 5) {
            last_pct = pct;
            ESP_LOGI(TAG, "OTA %d%%", pct);
            app.Schedule([pct]() {
                char m[24];
                snprintf(m, sizeof(m), "Оновлення %d%%", pct);
                if (auto d = Board::GetInstance().GetDisplay()) d->SetChatMessage("system", m);
            });
        }
        vTaskDelay(1);  // let Wi-Fi / lwIP breathe between flash writes
    }
    free(buf);
    if (!ok) {
        esp_ota_abort(ota);
        restore();
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Помилка запису (це app .bin?)");
    }
    if (esp_ota_end(ota) != ESP_OK || esp_ota_set_boot_partition(part) != ESP_OK) {
        restore();
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Образ не пройшов перевірку");
    }
    httpd_resp_sendstr(req, "Готово, перезавантаження…");
    RebootLater();
    return ESP_OK;
}

}  // namespace

void RsaWeb::InstallLogHook() {
    if (g_log) return;
    g_log = static_cast<char*>(heap_caps_malloc(kLogSize, MALLOC_CAP_SPIRAM));
    if (!g_log) return;
    g_prev_vprintf = esp_log_set_vprintf(LogVprintf);
}

void RsaWeb::Start() {
    if (server_) return;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.ctrl_port = 32780;
    config.max_uri_handlers = 20;
    config.stack_size = 6144;
    config.max_open_sockets = 4;  // lwIP sockets are shared with xiaozhi + MQTT
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 10;
    if (httpd_start(&server_, &config) != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed");
        server_ = nullptr;
        return;
    }
    struct Route { const char* uri; httpd_method_t m; esp_err_t (*h)(httpd_req_t*); };
    static const Route routes[] = {
        {"/", HTTP_GET, PageGet},
        {"/api/status", HTTP_GET, StatusGet},
        {"/api/set", HTTP_POST, SetPost},
        {"/api/prefs", HTTP_POST, PrefsPost},
        {"/api/mqtt", HTTP_POST, MqttPost},
        {"/api/net", HTTP_POST, NetPost},
        {"/api/pass", HTTP_POST, PassPost},
        {"/api/reboot", HTTP_POST, RebootPost},
        {"/api/portal", HTTP_POST, PortalPost},
        {"/api/log", HTTP_GET, LogGet},
        {"/api/ota", HTTP_POST, OtaPost},
        {"/api/cpu", HTTP_GET, CpuGet},
    };
    for (auto& r : routes) {
        httpd_uri_t u = {};
        u.uri = r.uri;
        u.method = r.m;
        u.handler = r.h;
        httpd_register_uri_handler(server_, &u);
    }
    RegisterFeatureRoutes(server_);
    ESP_LOGI(TAG, "web UI on http://%s/", WifiManager::GetInstance().GetIpAddress().c_str());
}

void RsaWeb::Stop() {
    if (server_) {
        httpd_stop(server_);
        server_ = nullptr;
    }
}
