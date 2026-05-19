#pragma once
#include "led_strip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const gpio_num_t LED_GPIO = GPIO_NUM_8;

static const uint8_t BR = 8;

enum class LedState {
    STEERING,      // solid blue        — not connected to HA
    JOINED,        // solid green       — connected, idle
    PRESSED,       // quick white blink — short press acknowledged
    LONG_WARNING,  // orange flashing   — hold detected (>2s), keep holding
    LONG_READY,    // solid orange      — long press complete, release to reset
    RESETTING,     // solid red         — rebooting
};

class Led {
public:
    static Led &get() {
        static Led inst;
        return inst;
    }

    void start() {
        led_strip_config_t strip_cfg = {};
        strip_cfg.strip_gpio_num        = LED_GPIO;
        strip_cfg.max_leds              = 1;
        strip_cfg.led_model             = LED_MODEL_WS2812;
        strip_cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;

        led_strip_rmt_config_t rmt_cfg = {};
        rmt_cfg.resolution_hz = 10 * 1000 * 1000;

        ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &strip_));
        led_strip_clear(strip_);

        xTaskCreate(task_, "led", 2048, nullptr, 3, nullptr);
    }

    void set(LedState s) { state_ = s; }

private:
    led_strip_handle_t strip_{nullptr};
    volatile LedState  state_{LedState::STEERING};

    void rgb(uint8_t r, uint8_t g, uint8_t b) {
        led_strip_set_pixel(strip_, 0, r, g, b);
        led_strip_refresh(strip_);
    }

    void off() { led_strip_clear(strip_); }

    static void task_(void *) {
        Led &self  = Led::get();
        bool blink = false;

        for (;;) {
            switch (self.state_) {
                case LedState::STEERING:
                    self.rgb(0, 0, BR);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    break;

                case LedState::JOINED:
                    self.rgb(0, BR, 0);
                    vTaskDelay(pdMS_TO_TICKS(100));
                    break;

                case LedState::PRESSED:
                    self.rgb(BR, BR, BR);
                    vTaskDelay(pdMS_TO_TICKS(80));
                    self.off();
                    vTaskDelay(pdMS_TO_TICKS(80));
                    self.rgb(BR, BR, BR);
                    vTaskDelay(pdMS_TO_TICKS(80));
                    self.off();
                    vTaskDelay(pdMS_TO_TICKS(80));
                    self.state_ = LedState::JOINED;
                    break;

                case LedState::LONG_WARNING:
                    blink = !blink;
                    if (blink) self.rgb(BR, BR / 2, 0);  // orange
                    else       self.off();
                    vTaskDelay(pdMS_TO_TICKS(200));
                    break;

                case LedState::LONG_READY:
                    self.rgb(BR, 0, 0);  // solid red
                    vTaskDelay(pdMS_TO_TICKS(100));
                    break;

                case LedState::RESETTING:
                    self.rgb(BR, 0, 0);  // solid red
                    vTaskDelay(pdMS_TO_TICKS(100));
                    break;
            }
        }
    }
};
