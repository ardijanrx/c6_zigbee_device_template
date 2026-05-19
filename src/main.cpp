#include "nvs_flash.h"
#include "esp_log.h"
#include "led.h"
#include "zigbee.h"
#include "button.h"

static const char *const MAIN_TAG = "main";

extern "C" void app_main() {
    // NVS is required for Zigbee commissioning data
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(MAIN_TAG, "Starting Zigbee end device");

    Led::get().start();
    ZigbeeDevice::get().start();
    Button::start();
}
