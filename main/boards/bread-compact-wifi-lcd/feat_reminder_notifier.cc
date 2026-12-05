// rsa: watches stored reminders and announces due ones with a sound and the text.
#include "feat_reminder_notifier.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "device_state.h"
#include "feat_reminder_store.h"
#include "feat_timer.h"

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <ctime>
#include <string>
#include <vector>

#define TAG "Reminder"

namespace {

TaskHandle_t task_handle = nullptr;

void NotifierTask(void*) {
    while (true) {
        // Do not talk over a conversation: a due reminder waits for the next pass.
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() == kDeviceStateIdle && time(nullptr) > 1700000000) {
            std::vector<reminder::Item> due;
            if (reminder::TakeDue(time(nullptr), due)) {
                for (const auto& item : due) {
                    std::string text = item.text;
                    app.Schedule([text]() {
                        auto& a = Application::GetInstance();
                        if (g_rsa_wake) g_rsa_wake();
                        a.Alert("Нагадування", text.c_str(), "surprised", Lang::Sounds::OGG_VIBRATION);
                        a.PlaySound(Lang::Sounds::OGG_VIBRATION);
                        ESP_LOGI(TAG, "Reminder: %s", text.c_str());
                    });
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}

}  // namespace

namespace reminder {

void StartNotifier() {
    if (task_handle != nullptr) return;
    if (xTaskCreate(NotifierTask, "reminder_notify", 4096, nullptr, 3, &task_handle) != pdPASS) {
        task_handle = nullptr;
        ESP_LOGE(TAG, "Failed to start the reminder task");
    }
}

}  // namespace reminder
