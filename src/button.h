#pragma once
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "zigbee.h"

static const char *const BTN_TAG = "button";

// GPIO9 = BOOT button on ESP32-C6 DevKitC-1, active LOW, internal pull-up
static const gpio_num_t BUTTON_GPIO     = GPIO_NUM_9;
static const uint32_t   DEBOUNCE_MS     = 30;
static const uint32_t   LONG_PRESS_MS   = 10000;
static const uint32_t   POLL_MS         = 10;

class Button {
public:
    static void start() {
        gpio_config_t io = {};
        io.pin_bit_mask = 1ULL << BUTTON_GPIO;
        io.mode         = GPIO_MODE_INPUT;
        io.pull_up_en   = GPIO_PULLUP_ENABLE;
        io.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io.intr_type    = GPIO_INTR_DISABLE;
        gpio_config(&io);

        xTaskCreate(task_, "button", 2048, nullptr, 4, nullptr);
    }

private:
    static void task_(void *) {
        bool     pressed       = false;
        uint32_t press_start   = 0;
        bool     long_fired    = false;

        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(POLL_MS));

            bool raw = (gpio_get_level(BUTTON_GPIO) == 0);

            if (raw && !pressed) {
                // Debounce: wait and re-check
                vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));
                if (gpio_get_level(BUTTON_GPIO) != 0) continue;
                pressed     = true;
                long_fired  = false;
                press_start = xTaskGetTickCount() * portTICK_PERIOD_MS;
                ESP_LOGI(BTN_TAG, "Press started");
            } else if (!raw && pressed) {
                uint32_t held = xTaskGetTickCount() * portTICK_PERIOD_MS - press_start;
                pressed = false;
                if (!long_fired && held >= DEBOUNCE_MS) {
                    ESP_LOGI(BTN_TAG, "Short press (%u ms)", held);
                    ZigbeeDevice::get().send_toggle();
                }
            } else if (raw && pressed && !long_fired) {
                uint32_t held = xTaskGetTickCount() * portTICK_PERIOD_MS - press_start;
                if (held >= LONG_PRESS_MS) {
                    long_fired = true;
                    ESP_LOGI(BTN_TAG, "Long press — factory reset");
                    ZigbeeDevice::get().factory_reset();
                }
            }
        }
    }
};
