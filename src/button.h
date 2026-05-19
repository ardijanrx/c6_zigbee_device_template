#pragma once
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "led.h"
#include "zigbee.h"

static const char *const BTN_TAG = "button";

static const gpio_num_t BUTTON_GPIO      = GPIO_NUM_9;
static const uint32_t   DEBOUNCE_MS      = 30;
static const uint32_t   WARN_PRESS_MS    = 2000;   // start flashing orange
static const uint32_t   LONG_PRESS_MS    = 10000;  // solid orange — release to reset
static const uint32_t   POLL_MS          = 10;

static inline uint32_t now_ms() {
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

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
        bool     pressed      = false;
        uint32_t press_start  = 0;
        bool     warned       = false;
        bool     ready        = false;

        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(POLL_MS));

            bool raw = (gpio_get_level(BUTTON_GPIO) == 0);

            if (raw && !pressed) {
                // Debounce
                vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));
                if (gpio_get_level(BUTTON_GPIO) != 0) continue;
                pressed     = true;
                warned      = false;
                ready       = false;
                press_start = now_ms();

            } else if (raw && pressed) {
                uint32_t held = now_ms() - press_start;

                if (!warned && held >= WARN_PRESS_MS) {
                    warned = true;
                    Led::get().set(LedState::LONG_WARNING);
                }
                if (!ready && held >= LONG_PRESS_MS) {
                    ready = true;
                    Led::get().set(LedState::LONG_READY);
                }

            } else if (!raw && pressed) {
                uint32_t held = now_ms() - press_start;
                pressed = false;

                if (ready) {
                    // Full long press completed — reset on release
                    ESP_LOGI(BTN_TAG, "Long press released (%lu ms) — factory reset", (unsigned long)held);
                    Led::get().set(LedState::RESETTING);
                    vTaskDelay(pdMS_TO_TICKS(800));
                    ZigbeeDevice::get().factory_reset();
                } else if (warned) {
                    // Cancelled — restore LED
                    ESP_LOGI(BTN_TAG, "Long press cancelled (%lu ms)", (unsigned long)held);
                    Led::get().set(ZigbeeDevice::get().joined() ? LedState::JOINED : LedState::STEERING);
                } else {
                    // Short press
                    ESP_LOGI(BTN_TAG, "Short press (%lu ms)", (unsigned long)held);
                    Led::get().set(LedState::PRESSED);
                    ZigbeeDevice::get().send_toggle();
                }
            }
        }
    }
};
