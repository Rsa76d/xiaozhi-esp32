// rsa: local web interface for the XiaoZhi speaker (status, controls, settings, OTA, log)
#pragma once

#include <esp_http_server.h>

class RsaWeb {
public:
    static RsaWeb& GetInstance() {
        static RsaWeb instance;
        return instance;
    }

    // Capture ESP_LOG output into a RAM ring buffer (call as early as possible).
    static void InstallLogHook();
    // Start the HTTP server on port 80 (station mode only).
    void Start();
    // Stop it (needed before the Wi-Fi config portal takes port 80).
    void Stop();

private:
    RsaWeb() = default;
    httpd_handle_t server_ = nullptr;
};
