#include "zigbee.h"

// The Zigbee stack calls this weak symbol — we provide the strong definition here.
extern "C" void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct) {
    ZigbeeDevice::get().on_signal(signal_struct);
}
