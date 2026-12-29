// rsa: Home Assistant device over MQTT discovery for the XiaoZhi speaker.
#pragma once

#include <mqtt.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <memory>
#include <cstdint>
#include <string>

class HaMqtt {
public:
    void RequestRediscover() { rediscover_ = true; }  // v47
    static HaMqtt& GetInstance() {
        static HaMqtt instance;
        return instance;
    }

    // Starts the background task. Settings come from the Wi-Fi portal (NVS "ha_mqtt").
    void Start();
    // Called from the display whenever a chat line is shown.
    void OnChat(const char* role, const char* content);

private:
    HaMqtt() = default;
    static void TaskEntry(void* arg);
    void Run();
    bool Connect();
    void PublishDiscovery();
    void PublishAll();
    void Pub(const std::string& sub_topic, const std::string& payload);
    void HandleMessage(const std::string& topic, const std::string& payload);

    std::unique_ptr<Mqtt> mqtt_;
    std::string id_;      // e.g. xiaozhi_a1b2c3
    std::string base_;    // e.g. xiaozhi/a1b2c3
    SemaphoreHandle_t lock_ = nullptr;
    std::string pending_user_;
    std::string pending_assistant_;
    bool user_dirty_ = false;
    bool assistant_dirty_ = false;
    bool rediscover_ = false;
    bool started_ = false;
    std::string last_ip_;
    int last_heroine_ = 0;  // v47
    int last_extra_ = INT32_MIN;  // v64: barge-in / mic2 / EQ change detector
    void PublishExtras();
};
