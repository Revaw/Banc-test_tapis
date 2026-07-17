#include "esp_stubs.h"

extern const esp_stub_t esp_stub_esp32c3;

const esp_stub_t *const esp_stub[ESP_MAX_CHIP] = {
    [ESP32C3_CHIP] = &esp_stub_esp32c3,
};

const esp_stub_t esp_stub_esp32p4rev1 = {0};
