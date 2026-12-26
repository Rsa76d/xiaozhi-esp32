// rsa: countdown timer, see feat_timer.h
#include "feat_timer.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display/display.h"

#include <esp_log.h>
#include <esp_timer.h>

#include <cstdio>

#define TAG "CountdownTimer"

namespace {

constexpr int64_t kUsPerSecond = 1000000;

int RemainingSecondsFrom(int64_t remaining_us) {
    return remaining_us <= 0 ? 0 : static_cast<int>((remaining_us + kUsPerSecond - 1) / kUsPerSecond);
}

std::string FormatSeconds(int seconds) {
    char buffer[16];
    if (seconds >= 3600) {
        snprintf(buffer, sizeof(buffer), "%d:%02d:%02d", seconds / 3600, (seconds % 3600) / 60, seconds % 60);
    } else {
        snprintf(buffer, sizeof(buffer), "%02d:%02d", seconds / 60, seconds % 60);
    }
    return buffer;
}

}  // namespace

void CountdownTimer::Install() {
    static esp_timer_handle_t handle = nullptr;
    if (handle) return;
    esp_timer_create_args_t args = {};
    args.callback = [](void*) {
        if (CountdownTimer::GetInstance().IsRunning()) {
            Application::GetInstance().Schedule([]() { CountdownTimer::GetInstance().Tick(); });
        }
    };
    args.name = "rsa_countdown";
    esp_timer_create(&args, &handle);
    esp_timer_start_periodic(handle, kUsPerSecond);
}

bool CountdownTimer::Start(int duration_seconds) {
    if (duration_seconds <= 0 || duration_seconds > kMaxDurationSeconds) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        end_time_us_ = esp_timer_get_time() + static_cast<int64_t>(duration_seconds) * kUsPerSecond;
        running_ = true;
    }
    ESP_LOGI(TAG, "Timer started for %d s", duration_seconds);
    return true;
}

bool CountdownTimer::Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_) return false;
    running_ = false;
    ESP_LOGI(TAG, "Timer stopped");
    return true;
}

bool CountdownTimer::IsRunning() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
}

int CountdownTimer::GetRemainingSeconds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_ ? RemainingSecondsFrom(end_time_us_ - esp_timer_get_time()) : 0;
}

std::string CountdownTimer::FormatRemaining() const {
    int s = GetRemainingSeconds();
    return s > 0 ? FormatSeconds(s) : std::string();
}

void CountdownTimer::Tick() {
    int remaining = 0;
    bool expired = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) return;
        int64_t us = end_time_us_ - esp_timer_get_time();
        if (us <= 0) {
            running_ = false;
            expired = true;
        } else {
            remaining = RemainingSecondsFrom(us);
        }
    }
    auto& app = Application::GetInstance();
    auto display = Board::GetInstance().GetDisplay();
    if (expired) {
        ESP_LOGI(TAG, "Timer expired");
        if (g_rsa_wake) g_rsa_wake();
        app.Alert("Таймер", "Час вийшов!", "surprised", Lang::Sounds::OGG_VIBRATION);
        app.PlaySound(Lang::Sounds::OGG_VIBRATION);
        app.PlaySound(Lang::Sounds::OGG_VIBRATION);
        return;
    }
    // The status bar shows the clock while idle; a short notification overlays it.
#ifndef CONFIG_LCD_ILI9341_320X240_RSA  // v46: the 320x240 top bar shows the countdown itself
    if (display && app.GetDeviceState() == kDeviceStateIdle) {
        display->ShowNotification("Таймер " + FormatSeconds(remaining), 1500);
    }
#else
    (void)display;
    (void)remaining;
#endif
}
