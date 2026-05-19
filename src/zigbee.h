#pragma once
#include "esp_zigbee_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "led.h"

static const char *const ZB_TAG = "zigbee";

class ZigbeeDevice {
public:
    static ZigbeeDevice &get() {
        static ZigbeeDevice inst;
        return inst;
    }

    // Call from app_main before spawning the zigbee task
    void start() {
        esp_zb_platform_config_t cfg = {};
        cfg.radio_config.radio_mode         = ZB_RADIO_MODE_NATIVE;
        cfg.host_config.host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE;
        ESP_ERROR_CHECK(esp_zb_platform_config(&cfg));
        xTaskCreate(task_, "zb_main", 4096, nullptr, 5, nullptr);
    }

    // Send ZCL Toggle to the coordinator (addr 0x0000, ep 1)
    void send_toggle() {
        if (!joined_) {
            ESP_LOGW(ZB_TAG, "Not joined — ignoring toggle");
            return;
        }
        esp_zb_zcl_on_off_cmd_t cmd = {};
        cmd.zcl_basic_cmd.src_endpoint          = ZB_ENDPOINT;
        cmd.zcl_basic_cmd.dst_endpoint          = 1;
        cmd.zcl_basic_cmd.dst_addr_u.addr_short = 0x0000;
        cmd.address_mode  = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
        cmd.on_off_cmd_id = ESP_ZB_ZCL_CMD_ON_OFF_TOGGLE_ID;

        esp_zb_lock_acquire(portMAX_DELAY);
        esp_zb_zcl_on_off_cmd_req(&cmd);
        esp_zb_lock_release();
        ESP_LOGI(ZB_TAG, "Toggle sent");
    }

    // Clear Zigbee NVS and reboot for fresh pairing
    void factory_reset() {
        ESP_LOGI(ZB_TAG, "Factory reset — clearing Zigbee NVS");
        esp_zb_factory_reset();
    }

    bool joined() const { return joined_; }

    // Called from the C signal handler in zigbee.cpp
    void on_signal(esp_zb_app_signal_t *sig) {
        auto type = static_cast<esp_zb_app_signal_type_t>(*sig->p_app_signal);
        switch (type) {
            case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
                break;
            case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
            case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
                if (sig->esp_err_status == ESP_OK) {
                    if (esp_zb_bdb_is_factory_new()) {
                        ESP_LOGI(ZB_TAG, "New device — starting network steering");
                        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
                    } else {
                        ESP_LOGI(ZB_TAG, "Rejoined network");
                        joined_ = true;
                        Led::get().set(LedState::JOINED);
                    }
                }
                break;
            case ESP_ZB_BDB_SIGNAL_STEERING:
                if (sig->esp_err_status == ESP_OK) {
                    ESP_LOGI(ZB_TAG, "Joined Zigbee network");
                    joined_ = true;
                    Led::get().set(LedState::JOINED);
                } else {
                    ESP_LOGW(ZB_TAG, "Steering failed — retrying");
                    esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
                }
                break;
            default:
                break;
        }
    }

private:
    static const uint8_t ZB_ENDPOINT = 1;
    bool joined_{false};

    static void task_(void *) {
        esp_zb_cfg_t zb_cfg = {};
        zb_cfg.esp_zb_role       = ESP_ZB_DEVICE_TYPE_ED;
        zb_cfg.install_code_policy = false;

        esp_zb_init(&zb_cfg);

        // Basic cluster (server)
        esp_zb_basic_cluster_cfg_t basic_cfg = {};
        basic_cfg.zcl_version  = 3;
        basic_cfg.power_source = 0x03;  // battery
        esp_zb_attribute_list_t *basic_attrs = esp_zb_basic_cluster_create(&basic_cfg);

        // Identify cluster (server)
        esp_zb_identify_cluster_cfg_t identify_cfg = { .identify_time = 0 };
        esp_zb_attribute_list_t *identify_attrs = esp_zb_identify_cluster_create(&identify_cfg);

        // On/Off cluster (client — for sending commands)
        esp_zb_on_off_cluster_cfg_t on_off_cfg = { .on_off = false };
        esp_zb_attribute_list_t *on_off_attrs = esp_zb_on_off_cluster_create(&on_off_cfg);

        esp_zb_cluster_list_t *clusters = esp_zb_zcl_cluster_list_create();
        esp_zb_cluster_list_add_basic_cluster(clusters, basic_attrs, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
        esp_zb_cluster_list_add_identify_cluster(clusters, identify_attrs, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
        esp_zb_cluster_list_add_on_off_cluster(clusters, on_off_attrs, ESP_ZB_ZCL_CLUSTER_CLIENT_ROLE);

        esp_zb_endpoint_config_t ep_cfg = {};
        ep_cfg.endpoint           = ZB_ENDPOINT;
        ep_cfg.app_profile_id     = ESP_ZB_AF_HA_PROFILE_ID;
        ep_cfg.app_device_id      = ESP_ZB_HA_ON_OFF_SWITCH_DEVICE_ID;
        ep_cfg.app_device_version = 0;

        esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();
        esp_zb_ep_list_add_ep(ep_list, clusters, ep_cfg);
        esp_zb_device_register(ep_list);

        esp_zb_set_primary_network_channel_set(ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK);
        ESP_ERROR_CHECK(esp_zb_start(false));
        esp_zb_stack_main_loop();
        vTaskDelete(nullptr);
    }
};
