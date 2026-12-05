// rsa: tiny JSON lists kept as NVS blobs in namespace "rsa_lists".
#include "feat_list_storage.h"

#include <esp_log.h>
#include <nvs.h>

#include <cstring>

#define TAG "ListStorage"

namespace list_storage {

namespace {
// NVS keys are limited to 15 characters: "reminders.json" -> "reminders".
std::string KeyFor(const char* file_name) {
    std::string key(file_name);
    if (auto dot = key.find('.'); dot != std::string::npos) {
        key.resize(dot);
    }
    if (key.size() > 15) {
        key.resize(15);
    }
    return key;
}
}  // namespace

bool Read(const char* file_name, std::string& text) {
    text.clear();
    nvs_handle_t h;
    if (nvs_open("rsa_lists", NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    const std::string key = KeyFor(file_name);
    size_t len = 0;
    esp_err_t err = nvs_get_blob(h, key.c_str(), nullptr, &len);
    if (err == ESP_OK && len > 0) {
        text.resize(len);
        err = nvs_get_blob(h, key.c_str(), text.data(), &len);
        text.resize(err == ESP_OK ? len : 0);
    }
    nvs_close(h);
    return err == ESP_OK && !text.empty();
}

bool Write(const char* file_name, const std::string& text) {
    if (text.size() > kMaxBytes) {
        ESP_LOGW(TAG, "%s too large: %u bytes", file_name, static_cast<unsigned>(text.size()));
        return false;
    }
    nvs_handle_t h;
    if (nvs_open("rsa_lists", NVS_READWRITE, &h) != ESP_OK) {
        return false;
    }
    const std::string key = KeyFor(file_name);
    esp_err_t err = nvs_set_blob(h, key.c_str(), text.data(), text.size());
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "write %s failed: %s", file_name, esp_err_to_name(err));
    }
    return err == ESP_OK;
}

}  // namespace list_storage
