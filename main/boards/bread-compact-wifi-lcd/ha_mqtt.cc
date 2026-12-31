// rsa: Home Assistant device over MQTT discovery for the XiaoZhi speaker.
#include "ha_mqtt.h"

#include "application.h"
#include "board.h"
#include "settings.h"
#include "system_info.h"
#include "config.h"
#include "rsa_codec.h"
#include "rsa_lcd.h"
#include "rsa_heroine.h"
#include "rsa_web.h"
#include "rsa_prefs.h"
#include "engines/rsa_afe_hooks.h"
#include "display.h"

#include <cJSON.h>
#include <wifi_manager.h>
#include <lvgl.h>
#include <esp_app_desc.h>
#include <esp_log.h>
#include <esp_heap_caps.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdlib>

// v69: AEC mode names (web uses 0/1/2, HA a select with these labels)
static const char* const kAecModeNames[3] = {"Вимкнене", "Увімкнене", "Коли Робік говорить"};
// v70: mic high-pass choices (same order as RsaSimplexCodec::kHpfChoices)
static const char* const kHpfNames[5] = {"Вимкнено", "80 Гц", "120 Гц", "150 Гц", "200 Гц"};

// v64: second mic flag (applied at boot), read once
static int RsaMic2Flag() {
#ifdef CONFIG_RSA_AUDIO_ES8311_ES7210
    static const int v = Settings("rsa", false).GetInt("mic2", 1) != 0;
    return v;
#else
    return -1;
#endif
}

#define TAG "HaMqtt"

static RsaSimplexCodec* RsaCodec() {
#if defined(AUDIO_I2S_METHOD_SIMPLEX) || defined(CONFIG_RSA_AUDIO_ES8311_ES7210)
    return g_rsa_codec_ok ? static_cast<RsaSimplexCodec*>(Board::GetInstance().GetAudioCodec()) : nullptr;
#else
    return nullptr;
#endif
}

namespace {

const char* StateName(DeviceState s) {
    switch (s) {
        case kDeviceStateStarting: return "starting";
        case kDeviceStateWifiConfiguring: return "wifi_config";
        case kDeviceStateIdle: return "idle";
        case kDeviceStateConnecting: return "connecting";
        case kDeviceStateListening: return "listening";
        case kDeviceStateSpeaking: return "speaking";
        case kDeviceStateNotifying: return "notifying";
        case kDeviceStateUpgrading: return "upgrading";
        case kDeviceStateActivating: return "activating";
        case kDeviceStateAudioTesting: return "audio_testing";
        case kDeviceStateFatalError: return "error";
        default: return "unknown";
    }
}

// HA keeps sensor states up to 255 chars; cut on a UTF-8 boundary.
std::string Clip(const std::string& s, size_t max_bytes = 250) {
    if (s.size() <= max_bytes) {
        return s;
    }
    size_t n = max_bytes;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) {
        n--;
    }
    return s.substr(0, n) + "…";
}

std::string ToString(cJSON* json) {
    char* str = cJSON_PrintUnformatted(json);
    std::string out = str ? str : "";
    cJSON_free(str);
    cJSON_Delete(json);
    return out;
}

}  // namespace

void HaMqtt::Start() {
    if (started_) {
        return;
    }
    started_ = true;
    lock_ = xSemaphoreCreateMutex();
    auto mac = SystemInfo::GetMacAddress();
    mac.erase(std::remove(mac.begin(), mac.end(), ':'), mac.end());
    std::transform(mac.begin(), mac.end(), mac.begin(), ::tolower);
    auto suffix = mac.size() > 6 ? mac.substr(mac.size() - 6) : mac;
    id_ = "xiaozhi_" + suffix;
    base_ = "xiaozhi/" + suffix;
    xTaskCreate(TaskEntry, "ha_mqtt", 6144, this, 2, nullptr);
}

void HaMqtt::OnChat(const char* role, const char* content) {
    if (!started_ || role == nullptr || content == nullptr || content[0] == '\0') {
        return;
    }
    bool is_user = strcmp(role, "user") == 0;
    bool is_assistant = strcmp(role, "assistant") == 0;
    if (!is_user && !is_assistant) {
        return;
    }
    xSemaphoreTake(lock_, portMAX_DELAY);
    if (is_user) {
        pending_user_ = Clip(content);
        user_dirty_ = true;
    } else {
        pending_assistant_ = Clip(content);
        assistant_dirty_ = true;
    }
    xSemaphoreGive(lock_);
}

void HaMqtt::TaskEntry(void* arg) {
    static_cast<HaMqtt*>(arg)->Run();
    vTaskDelete(nullptr);
}

void HaMqtt::Pub(const std::string& sub_topic, const std::string& payload) {
    if (mqtt_ && mqtt_->IsConnected()) {
        mqtt_->Publish(base_ + "/" + sub_topic, payload);
    }
}

bool HaMqtt::Connect() {
    Settings settings("ha_mqtt", false);
    if (!settings.GetBool("enabled", false)) {
        return false;
    }
    auto host = settings.GetString("host");
    if (host.empty()) {
        return false;
    }
    int port = settings.GetInt("port", 1883);
    auto user = settings.GetString("user");
    auto password = settings.GetString("password");

    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        return false;
    }
    mqtt_ = network->CreateMqtt(1);
    mqtt_->SetKeepAlive(60);
    mqtt_->OnConnected([this]() { rediscover_ = true; });
    mqtt_->OnMessage([this](const std::string& topic, const std::string& payload) {
        HandleMessage(topic, payload);
    });
    ESP_LOGI(TAG, "Connecting to %s:%d as %s", host.c_str(), port, id_.c_str());
    auto result = mqtt_->Connect(host, port, id_, user, password);
    if (!result) {
        ESP_LOGW(TAG, "MQTT connect failed");
        mqtt_.reset();
        return false;
    }
    mqtt_->Subscribe(base_ + "/volume/set");
    mqtt_->Subscribe(base_ + "/brightness/set");
    mqtt_->Subscribe(base_ + "/wake/press");
    mqtt_->Subscribe(base_ + "/mic_gain/set");
    mqtt_->Subscribe(base_ + "/lcd_vcom/set");
    mqtt_->Subscribe(base_ + "/lcd_gamma/set");
    mqtt_->Subscribe(base_ + "/lcd_contrast/set");
    mqtt_->Subscribe(base_ + "/wake_thr/set");
    mqtt_->Subscribe(base_ + "/mic_ns/set");
    mqtt_->Subscribe(base_ + "/mic_agc/set");
    mqtt_->Subscribe(base_ + "/heroine/set");
    mqtt_->Subscribe(base_ + "/barge/set");  // v64
    mqtt_->Subscribe(base_ + "/duck/set");   // v65
    mqtt_->Subscribe(base_ + "/aec/set");    // v69
    mqtt_->Subscribe(base_ + "/hpf/set");    // v70
    for (const char* k : {"night_on", "night_from", "night_to", "vol_day", "vol_night"}) {  // v71
        mqtt_->Subscribe(base_ + "/" + k + "/set");
    }
    if (RsaMic2Flag() >= 0) mqtt_->Subscribe(base_ + "/mic2/set");
    for (int i = 0; i < RsaSimplexCodec::kEqBands; i++) mqtt_->Subscribe(base_ + "/eq" + std::to_string(i) + "/set");
    mqtt_->Subscribe("homeassistant/status");
    rediscover_ = true;
    return true;
}

void HaMqtt::HandleMessage(const std::string& topic, const std::string& payload) {
    auto& app = Application::GetInstance();
    if (topic == "homeassistant/status") {
        if (payload == "online") {
            rediscover_ = true;
        }
        return;
    }
    if (topic == base_ + "/volume/set") {
        int v = std::clamp(atoi(payload.c_str()), 0, 100);
        app.Schedule([v]() {
            auto codec = Board::GetInstance().GetAudioCodec();
            if (codec) {
                codec->SetOutputVolume(v);
            }
        });
    } else if (topic == base_ + "/brightness/set") {
        int v = std::clamp(atoi(payload.c_str()), 0, 100);
        app.Schedule([v]() {
            auto backlight = Board::GetInstance().GetBacklight();
            if (backlight) {
                backlight->SetBrightness(v, true);
            }
        });
    } else if (topic == base_ + "/mic_gain/set") {
        int db = std::clamp(atoi(payload.c_str()), 0, RsaSimplexCodec::kMaxMicGainDb);
        app.Schedule([db]() {
            if (auto codec = RsaCodec()) {
                codec->SetMicGainDb(db);
            }
        });
    } else if (topic == base_ + "/wake_thr/set") {
        int v = atoi(payload.c_str());
        app.Schedule([v]() { RsaPrefs::SetWakeThr(v); });
    } else if (topic == base_ + "/mic_ns/set" || topic == base_ + "/mic_agc/set") {
        const bool on = payload == "ON";
        const bool ns = topic == base_ + "/mic_ns/set";
        app.Schedule([on, ns]() { ns ? RsaPrefs::SetNs(on) : RsaPrefs::SetAgc(on); });
    } else if (topic == base_ + "/night_on/set") {
        const int on = payload == "ON";
        app.Schedule([on]() { RsaPrefs::SetNight("night_on", on); });
    } else if (topic == base_ + "/night_from/set" || topic == base_ + "/night_to/set") {
        int h = 0, m = 0;
        if (sscanf(payload.c_str(), "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) {
            const bool from = topic == base_ + "/night_from/set";
            const int v = h * 60 + m;
            app.Schedule([from, v]() { RsaPrefs::SetNight(from ? "night_from" : "night_to", v); });
        }
    } else if (topic == base_ + "/vol_day/set" || topic == base_ + "/vol_night/set") {
        const bool day = topic == base_ + "/vol_day/set";
        const int v = atoi(payload.c_str());
        app.Schedule([day, v]() { RsaPrefs::SetNight(day ? "vol_day" : "vol_night", v); });
    } else if (topic == base_ + "/hpf/set") {
        for (int i = 0; i < 5; i++) {
            if (payload == kHpfNames[i]) {
                const int hz = RsaSimplexCodec::kHpfChoices[i];
                app.Schedule([hz]() {
                    if (auto codec = RsaCodec()) codec->SetHpfHz(hz);
                });
            }
        }
    } else if (topic == base_ + "/aec/set") {
        for (int i = 0; i < 3; i++) {
            if (payload == kAecModeNames[i]) app.Schedule([i]() { RsaPrefs::SetAecMode(i); });
        }
    } else if (topic == base_ + "/duck/set") {
        const int db = atoi(payload.c_str());
        app.Schedule([db]() { RsaPrefs::SetDuckDb(db); });
    } else if (topic == base_ + "/barge/set") {
        const bool on = payload == "ON";
        app.Schedule([on]() { RsaPrefs::SetBargeIn(on); });
    } else if (topic == base_ + "/mic2/set") {
        const int on = payload == "ON" ? 1 : 0;
        if (on != RsaMic2Flag()) {
            Settings st("rsa", true);
            st.SetInt("mic2", on);  // applied at the next boot
            st.SetInt("mic2_try", 0);
            Pub("mic2", on ? "ON" : "OFF");
            RsaPrefs::RestartSoon();
        }
    } else if (topic.rfind(base_ + "/eq", 0) == 0 && topic.size() > 4 &&
               topic.compare(topic.size() - 4, 4, "/set") == 0) {
        const int band = atoi(topic.c_str() + base_.size() + 3);
        const int db = std::clamp(atoi(payload.c_str()), -RsaSimplexCodec::kEqMaxDb, RsaSimplexCodec::kEqMaxDb);
        if (band >= 0 && band < RsaSimplexCodec::kEqBands) {
            app.Schedule([band, db]() {
                if (auto codec = RsaCodec()) {
                    auto g = codec->GetEq();
                    g[band] = db;
                    codec->SetEq(g);
                }
            });
        }
    } else if (topic == base_ + "/heroine/set") {
        for (int i = 0; i < g_rsa_heroine_count; i++) {
            if (payload == kRsaHeroineNames[i] && g_rsa_set_heroine) g_rsa_set_heroine(i + 1);
        }
    } else if (topic == base_ + "/lcd_contrast/set") {
        int v = std::clamp(atoi(payload.c_str()), 0, 100);
        app.Schedule([v]() {
            DisplayLockGuard lock(Board::GetInstance().GetDisplay());
            RsaLcd::SetContrast(v);
            lv_obj_invalidate(lv_screen_active());
            lv_obj_invalidate(lv_layer_top());
        });
    } else if (topic == base_ + "/lcd_vcom/set" || topic == base_ + "/lcd_gamma/set") {
        const bool is_vcom = topic == base_ + "/lcd_vcom/set";
        int v = atoi(payload.c_str());
        app.Schedule([is_vcom, v]() {
            DisplayLockGuard lock(Board::GetInstance().GetDisplay());
            if (is_vcom) {
                RsaLcd::SetVcom(v);
            } else {
                RsaLcd::SetGamma(v);
            }
        });
    } else if (topic == base_ + "/wake/press") {
        app.Schedule([]() {
            auto& a = Application::GetInstance();
            if (a.GetDeviceState() == kDeviceStateIdle) {
                a.ToggleChatState();
            }
        });
    }
}

void HaMqtt::PublishDiscovery() {
    auto device = [this]() {
        cJSON* dev = cJSON_CreateObject();
        cJSON* ids = cJSON_CreateArray();
        cJSON_AddItemToArray(ids, cJSON_CreateString(id_.c_str()));
        cJSON_AddItemToObject(dev, "identifiers", ids);
        cJSON_AddStringToObject(dev, "name", "XiaoZhi Robik");
        cJSON_AddStringToObject(dev, "manufacturer", "Rsa76d");
        cJSON_AddStringToObject(dev, "model", "XiaoZhi ESP32-S3");
        cJSON_AddStringToObject(dev, "sw_version", esp_app_get_description()->version);
        std::string ip = WifiManager::GetInstance().GetIpAddress();
        if (!ip.empty()) {
            cJSON_AddStringToObject(dev, "configuration_url", ("http://" + ip + "/").c_str());
        }
        return dev;
    };
    auto entity = [&](const char* component, const char* object_id, const char* name,
                      const char* icon) {
        cJSON* c = cJSON_CreateObject();
        cJSON_AddStringToObject(c, "name", name);
        cJSON_AddStringToObject(c, "unique_id", (id_ + "_" + object_id).c_str());
        cJSON_AddStringToObject(c, "object_id", (id_ + "_" + object_id).c_str());
        cJSON_AddStringToObject(c, "availability_topic", (base_ + "/status").c_str());
        if (icon) {
            cJSON_AddStringToObject(c, "icon", icon);
        }
        cJSON_AddItemToObject(c, "device", device());
        (void)component;
        return c;
    };
    auto send = [&](const char* component, const char* object_id, cJSON* c) {
        std::string topic = std::string("homeassistant/") + component + "/" + id_ + "/" +
                            object_id + "/config";
        mqtt_->Publish(topic, ToString(c));
    };

    cJSON* c = entity("sensor", "state", "State", "mdi:account-voice");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/state").c_str());
    send("sensor", "state", c);

    c = entity("sensor", "firmware", "Firmware", "mdi:chip");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/firmware").c_str());
    cJSON_AddStringToObject(c, "entity_category", "diagnostic");
    send("sensor", "firmware", c);

    c = entity("sensor", "wake_engine", "Wake engine", "mdi:ear-hearing");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/wake_engine").c_str());
    cJSON_AddStringToObject(c, "entity_category", "diagnostic");
    send("sensor", "wake_engine", c);

    c = entity("sensor", "ip", "IP address", "mdi:ip-network");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/ip").c_str());
    send("sensor", "ip", c);

    c = entity("number", "volume", "Volume", "mdi:volume-high");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/volume").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/volume/set").c_str());
    cJSON_AddNumberToObject(c, "min", 0);
    cJSON_AddNumberToObject(c, "max", 100);
    cJSON_AddStringToObject(c, "mode", "slider");
    cJSON_AddStringToObject(c, "unit_of_measurement", "%");
    send("number", "volume", c);

    c = entity("number", "brightness", "Screen brightness", "mdi:brightness-6");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/brightness").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/brightness/set").c_str());
    cJSON_AddNumberToObject(c, "min", 0);
    cJSON_AddNumberToObject(c, "max", 100);
    cJSON_AddStringToObject(c, "mode", "slider");
    cJSON_AddStringToObject(c, "unit_of_measurement", "%");
    send("number", "brightness", c);

    c = entity("number", "mic_gain", "Mic gain", "mdi:microphone-plus");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/mic_gain").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/mic_gain/set").c_str());
    cJSON_AddNumberToObject(c, "min", 0);
    cJSON_AddNumberToObject(c, "max", RsaSimplexCodec::kMaxMicGainDb);
    cJSON_AddNumberToObject(c, "step", 1);
    cJSON_AddStringToObject(c, "mode", "slider");
    cJSON_AddStringToObject(c, "unit_of_measurement", "dB");
    send("number", "mic_gain", c);

    c = entity("number", "wake_thr", "Wake word threshold", "mdi:account-voice");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/wake_thr").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/wake_thr/set").c_str());
    cJSON_AddNumberToObject(c, "min", 0);
    cJSON_AddNumberToObject(c, "max", 95);
    cJSON_AddNumberToObject(c, "step", 5);
    cJSON_AddStringToObject(c, "unit_of_measurement", "%");
    cJSON_AddStringToObject(c, "mode", "slider");
    send("number", "wake_thr", c);

    if (g_rsa_heroine_count > 0) {
        c = entity("select", "heroine", "Heroine", "mdi:face-woman-shimmer");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/heroine").c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/heroine/set").c_str());
        cJSON* opts = cJSON_AddArrayToObject(c, "options");
        for (int i = 0; i < g_rsa_heroine_count; i++) cJSON_AddItemToArray(opts, cJSON_CreateString(kRsaHeroineNames[i]));
        send("select", "heroine", c);
    }

    c = entity("switch", "mic_ns", "Noise suppression", "mdi:microphone-settings");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/mic_ns").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/mic_ns/set").c_str());
    send("switch", "mic_ns", c);

    // v64: barge-in, second mic, speaker EQ
    c = entity("switch", "barge", "Barge-in by wake word", "mdi:account-voice");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/barge").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/barge/set").c_str());
    send("switch", "barge", c);

    c = entity("select", "aec_mode", "Echo cancellation", "mdi:surround-sound");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/aec").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/aec/set").c_str());
    {
        cJSON* opts = cJSON_AddArrayToObject(c, "options");
        for (const char* n : kAecModeNames) cJSON_AddItemToArray(opts, cJSON_CreateString(n));
    }
    send("select", "aec_mode", c);

    if (RsaCodec()) {
        c = entity("select", "mic_hpf", "Mic high-pass", "mdi:sine-wave");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/hpf").c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/hpf/set").c_str());
        cJSON* opts = cJSON_AddArrayToObject(c, "options");
        for (const char* n : kHpfNames) cJSON_AddItemToArray(opts, cJSON_CreateString(n));
        send("select", "mic_hpf", c);
    }

    // v71: night mode
    c = entity("switch", "night_on", "Night mode", "mdi:weather-night");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/night_on").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/night_on/set").c_str());
    send("switch", "night_on", c);
    for (int i = 0; i < 2; i++) {
        const char* id = i ? "night_to" : "night_from";
        c = entity("text", id, i ? "Night until" : "Night from", i ? "mdi:weather-sunset-up" : "mdi:weather-sunset-down");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/" + id).c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/" + id + "/set").c_str());
        cJSON_AddStringToObject(c, "pattern", "^([01][0-9]|2[0-3]):[0-5][0-9]$");
        cJSON_AddNumberToObject(c, "min", 5);
        cJSON_AddNumberToObject(c, "max", 5);
        send("text", id, c);
    }
    for (int i = 0; i < 2; i++) {
        const char* id = i ? "vol_night" : "vol_day";
        c = entity("number", id, i ? "Volume at night" : "Volume by day", i ? "mdi:volume-low" : "mdi:volume-high");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/" + id).c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/" + id + "/set").c_str());
        cJSON_AddNumberToObject(c, "min", 0);
        cJSON_AddNumberToObject(c, "max", 100);
        cJSON_AddNumberToObject(c, "step", 1);
        cJSON_AddStringToObject(c, "unit_of_measurement", "%");
        cJSON_AddStringToObject(c, "mode", "slider");
        send("number", id, c);
    }

    c = entity("number", "duck", "Mic ducking while speaking (max)", "mdi:microphone-minus");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/duck").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/duck/set").c_str());
    cJSON_AddNumberToObject(c, "min", 0);
    cJSON_AddNumberToObject(c, "max", 24);
    cJSON_AddNumberToObject(c, "step", 3);
    cJSON_AddStringToObject(c, "unit_of_measurement", "dB");
    cJSON_AddStringToObject(c, "mode", "slider");
    send("number", "duck", c);

    if (RsaMic2Flag() >= 0) {
        c = entity("switch", "mic2", "Second microphone", "mdi:microphone-plus");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/mic2").c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/mic2/set").c_str());
        send("switch", "mic2", c);
    }

    if (RsaCodec()) {
        for (int i = 0; i < RsaSimplexCodec::kEqBands; i++) {
            const uint32_t f = RsaSimplexCodec::kEqFreqs[i];
            const std::string id = "eq" + std::to_string(i);
            const std::string name = "EQ " + (f >= 1000 ? std::to_string(f / 1000) + " kHz" : std::to_string(f) + " Hz");
            c = entity("number", id.c_str(), name.c_str(), "mdi:equalizer");
            cJSON_AddStringToObject(c, "state_topic", (base_ + "/" + id).c_str());
            cJSON_AddStringToObject(c, "command_topic", (base_ + "/" + id + "/set").c_str());
            cJSON_AddNumberToObject(c, "min", -RsaSimplexCodec::kEqMaxDb);
            cJSON_AddNumberToObject(c, "max", RsaSimplexCodec::kEqMaxDb);
            cJSON_AddNumberToObject(c, "step", 1);
            cJSON_AddStringToObject(c, "unit_of_measurement", "dB");
            cJSON_AddStringToObject(c, "mode", "slider");
            send("number", id.c_str(), c);
        }
    }

    c = entity("switch", "mic_agc", "Mic AGC", "mdi:tune-vertical");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/mic_agc").c_str());
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/mic_agc/set").c_str());
    send("switch", "mic_agc", c);

    if (RsaLcd::available()) {
        c = entity("number", "lcd_vcom", "LCD contrast (VCOM)", "mdi:contrast-box");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/lcd_vcom").c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/lcd_vcom/set").c_str());
        cJSON_AddNumberToObject(c, "min", 0);
        cJSON_AddNumberToObject(c, "max", 63);
        cJSON_AddNumberToObject(c, "step", 1);
        cJSON_AddStringToObject(c, "mode", "slider");
        send("number", "lcd_vcom", c);

        c = entity("number", "lcd_gamma", "LCD gamma curve", "mdi:chart-bell-curve");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/lcd_gamma").c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/lcd_gamma/set").c_str());
        cJSON_AddNumberToObject(c, "min", 1);
        cJSON_AddNumberToObject(c, "max", RsaLcd::gamma_max());
        cJSON_AddNumberToObject(c, "step", 1);
        cJSON_AddStringToObject(c, "mode", "box");
        send("number", "lcd_gamma", c);

        if (RsaLcd::contrast_available()) {
        c = entity("number", "lcd_contrast", "LCD contrast", "mdi:contrast-circle");
        cJSON_AddStringToObject(c, "state_topic", (base_ + "/lcd_contrast").c_str());
        cJSON_AddStringToObject(c, "command_topic", (base_ + "/lcd_contrast/set").c_str());
        cJSON_AddNumberToObject(c, "min", 0);
        cJSON_AddNumberToObject(c, "max", 100);
        cJSON_AddNumberToObject(c, "step", 5);
        cJSON_AddStringToObject(c, "mode", "slider");
        send("number", "lcd_contrast", c);
        }
    }

    c = entity("button", "wake", "Wake up", "mdi:microphone");
    cJSON_AddStringToObject(c, "command_topic", (base_ + "/wake/press").c_str());
    send("button", "wake", c);

    // v67: free internal RAM, now and the lowest since boot
    c = entity("sensor", "ram_free", "Free RAM", "mdi:memory");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/ram_free").c_str());
    cJSON_AddStringToObject(c, "unit_of_measurement", "KB");
    cJSON_AddStringToObject(c, "state_class", "measurement");
    cJSON_AddStringToObject(c, "entity_category", "diagnostic");
    send("sensor", "ram_free", c);

    c = entity("sensor", "ram_min", "Free RAM minimum", "mdi:memory-arrow-down");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/ram_min").c_str());
    cJSON_AddStringToObject(c, "unit_of_measurement", "KB");
    cJSON_AddStringToObject(c, "state_class", "measurement");
    cJSON_AddStringToObject(c, "entity_category", "diagnostic");
    send("sensor", "ram_min", c);

    c = entity("sensor", "last_user", "Last phrase (user)", "mdi:account");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/user").c_str());
    send("sensor", "last_user", c);

    c = entity("sensor", "last_assistant", "Last phrase (assistant)", "mdi:robot");
    cJSON_AddStringToObject(c, "state_topic", (base_ + "/assistant").c_str());
    send("sensor", "last_assistant", c);
}

void HaMqtt::PublishAll() {
    auto& board = Board::GetInstance();
    Pub("status", "online");
    Pub("state", StateName(Application::GetInstance().GetDeviceState()));
    last_ip_ = WifiManager::GetInstance().GetIpAddress();
    Pub("ip", last_ip_);
    Pub("firmware", esp_app_get_description()->version);
    if (auto codec = board.GetAudioCodec()) {
        Pub("volume", std::to_string(codec->output_volume()));
    }
    if (auto backlight = board.GetBacklight()) {
        Pub("brightness", std::to_string(backlight->brightness()));
    }
    if (auto codec = RsaCodec()) {
        Pub("mic_gain", std::to_string(codec->mic_gain_db()));
    }
    Pub("wake_thr", std::to_string(RsaPrefs::wake_thr.load()));
    Pub("mic_ns", RsaPrefs::mic_ns.load() ? "ON" : "OFF");
    Pub("mic_agc", RsaPrefs::mic_agc.load() ? "ON" : "OFF");
    if (g_rsa_heroine > 0) Pub("heroine", kRsaHeroineNames[g_rsa_heroine - 1]);
    PublishExtras();
    if (RsaLcd::available()) {
        Pub("lcd_vcom", std::to_string(RsaLcd::vcom()));
        Pub("lcd_gamma", std::to_string(RsaLcd::gamma()));
        Pub("lcd_contrast", std::to_string(RsaLcd::contrast()));
    }
}

void HaMqtt::PublishExtras() {
    Pub("barge", RsaAudio::barge_in.load() ? "ON" : "OFF");
    Pub("duck", std::to_string(RsaAudio::duck_db.load()));
    Pub("aec", kAecModeNames[std::clamp(RsaAudio::aec_mode.load(), 0, 2)]);
    {  // v71
        char t[24];
        Pub("night_on", RsaPrefs::night_on.load() ? "ON" : "OFF");
        snprintf(t, sizeof(t), "%02d:%02d", RsaPrefs::night_from.load() / 60, RsaPrefs::night_from.load() % 60);
        Pub("night_from", t);
        snprintf(t, sizeof(t), "%02d:%02d", RsaPrefs::night_to.load() / 60, RsaPrefs::night_to.load() % 60);
        Pub("night_to", t);
        Pub("vol_day", std::to_string(RsaPrefs::vol_day.load()));
        Pub("vol_night", std::to_string(RsaPrefs::vol_night.load()));
    }
    if (auto codec = RsaCodec()) {
        for (int i = 0; i < 5; i++) {
            if (RsaSimplexCodec::kHpfChoices[i] == codec->hpf_hz()) Pub("hpf", kHpfNames[i]);
        }
    }
    if (RsaMic2Flag() >= 0) Pub("mic2", RsaMic2Flag() ? "ON" : "OFF");
    if (auto codec = RsaCodec()) {
        auto g = codec->GetEq();
        for (int i = 0; i < static_cast<int>(g.size()); i++) Pub("eq" + std::to_string(i), std::to_string(g[i]));
    }
}

void HaMqtt::Run() {
    auto& app = Application::GetInstance();
    // Wait until the device has been online at least once (Wi-Fi up, activated).
    while (app.GetDeviceState() != kDeviceStateIdle) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    RsaWeb::GetInstance().Start();  // v17: local web UI

    DeviceState last_state = kDeviceStateUnknown;
    int last_volume = -1;
    int last_brightness = -1;
    int last_mic_gain = -1;
    int last_vcom = -1;
    int last_gamma = -1;
    int last_contrast = -1;
    int last_mic = -1;
    int tick = 0;
    int retry_wait = 0;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(500));
        tick++;

        if (!mqtt_ || !mqtt_->IsConnected()) {
            if (retry_wait > 0) {
                retry_wait--;
                continue;
            }
            mqtt_.reset();
            if (!Connect()) {
                retry_wait = 60;  // 30 s
                continue;
            }
            last_state = kDeviceStateUnknown;
            last_volume = -1;
            last_brightness = -1;
            last_mic_gain = -1;
            last_vcom = -1;
            last_gamma = -1;
            last_contrast = -1;
            last_mic = -1;
            last_extra_ = INT32_MIN;
        }

        if (rediscover_) {
            rediscover_ = false;
            PublishDiscovery();
            vTaskDelay(pdMS_TO_TICKS(500));
            PublishAll();
            xSemaphoreTake(lock_, portMAX_DELAY);
            user_dirty_ = !pending_user_.empty();
            assistant_dirty_ = !pending_assistant_.empty();
            xSemaphoreGive(lock_);
        }

        auto state = app.GetDeviceState();
        if (state != last_state) {
            last_state = state;
            Pub("state", StateName(state));
        }
        auto& board = Board::GetInstance();
        if (auto codec = board.GetAudioCodec()) {
            int v = codec->output_volume();
            if (v != last_volume) {
                last_volume = v;
                Pub("volume", std::to_string(v));
            }
        }
        if (auto backlight = board.GetBacklight()) {
            int b = backlight->brightness();
            if (b != last_brightness) {
                last_brightness = b;
                Pub("brightness", std::to_string(b));
            }
        }

        if (auto codec = RsaCodec()) {
            int g = codec->mic_gain_db();
            if (g != last_mic_gain) {
                last_mic_gain = g;
                Pub("mic_gain", std::to_string(g));
            }
        }

        {  // v64: barge-in / second mic / EQ, published when anything changes
            int h = RsaCodec() ? RsaCodec()->hpf_hz() : 0;
            h = h * 131 + RsaPrefs::night_on.load() * 7 + RsaPrefs::night_from.load() * 3 + RsaPrefs::night_to.load() * 11 +
                RsaPrefs::vol_day.load() * 13 + RsaPrefs::vol_night.load() * 17;
            h = h * 7 + ((RsaAudio::aec_mode.load() * 25 + RsaAudio::duck_db.load()) * 2 + RsaAudio::barge_in.load()) * 3 + RsaMic2Flag();
            if (auto codec = RsaCodec()) {
                for (int g : codec->GetEq()) h = h * 31 + g + 12;
            }
            if (h != last_extra_) {
                last_extra_ = h;
                PublishExtras();
            }
        }
        if (RsaLcd::available()) {
            if (RsaLcd::vcom() != last_vcom) {
                last_vcom = RsaLcd::vcom();
                Pub("lcd_vcom", std::to_string(last_vcom));
            }
            {
                int mic = RsaPrefs::wake_thr.load() * 4 + RsaPrefs::mic_ns.load() * 2 + RsaPrefs::mic_agc.load();
                if (mic != last_mic) {
                    last_mic = mic;
                    Pub("wake_thr", std::to_string(RsaPrefs::wake_thr.load()));
                    Pub("mic_ns", RsaPrefs::mic_ns.load() ? "ON" : "OFF");
                    Pub("mic_agc", RsaPrefs::mic_agc.load() ? "ON" : "OFF");
                }
            }
            if (tick % 6 == 0) {  // every ~3 s: is the wake word engine listening and alive?
                static uint32_t last_frames = 0;
                static std::string last_wake;
                uint32_t f = RsaWakeStats::frames.load();
                std::string w = !RsaWakeStats::wakenet_on.load() ? "off" : (f == last_frames ? "stalled" : "listening");
                last_frames = f;
                if (w != last_wake || tick == 0) {
                    last_wake = w;
                    Pub("wake_engine", w);
                }
            }
            if (tick % 60 == 0) {  // v67: every ~30 s
                Pub("ram_free", std::to_string(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
                Pub("ram_min", std::to_string(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024));
            }
            if (tick % 20 == 0) {
                std::string ip = WifiManager::GetInstance().GetIpAddress();
                if (ip != last_ip_) {
                    last_ip_ = ip;
                    Pub("ip", ip);
                    rediscover_ = true;  // refresh configuration_url
                }
            }
            if (RsaLcd::contrast() != last_contrast) {
                last_contrast = RsaLcd::contrast();
                Pub("lcd_contrast", std::to_string(last_contrast));
            }
            if (g_rsa_heroine != last_heroine_ && g_rsa_heroine > 0) {
                last_heroine_ = g_rsa_heroine;
                Pub("heroine", kRsaHeroineNames[g_rsa_heroine - 1]);
            }
            if (RsaLcd::gamma() != last_gamma) {
                last_gamma = RsaLcd::gamma();
                Pub("lcd_gamma", std::to_string(last_gamma));
            }
        }

        std::string user, assistant;
        bool send_user = false, send_assistant = false;
        xSemaphoreTake(lock_, portMAX_DELAY);
        if (user_dirty_) {
            user = pending_user_;
            send_user = true;
            user_dirty_ = false;
        }
        if (assistant_dirty_) {
            assistant = pending_assistant_;
            send_assistant = true;
            assistant_dirty_ = false;
        }
        xSemaphoreGive(lock_);
        if (send_user) {
            Pub("user", user);
        }
        if (send_assistant) {
            Pub("assistant", assistant);
        }

        if (tick % 120 == 0) {  // heartbeat every 60 s
            Pub("status", "online");
        }
    }
}
