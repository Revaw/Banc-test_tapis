#include "esp_loader_protocol.h"

static esp_loader_error_t unsupported_initialize(esp_loader_t *loader, esp_loader_connect_args_t *args)
{
    (void)loader;
    (void)args;
    return ESP_LOADER_ERROR_UNSUPPORTED_FUNC;
}

static const esp_loader_protocol_ops_t unsupported_protocol_ops = {
    .initialize_conn = unsupported_initialize,
    .send_cmd = 0,
    .spi_attach = 0,
    .recv_stub_packet = 0,
    .send_stub_ack = 0,
    .mem_begin_cmd = 0,
    .mem_data_cmd = 0,
    .mem_end_cmd = 0,
};

const esp_loader_protocol_ops_t *esp_loader_get_spi_ops(void)
{
    return &unsupported_protocol_ops;
}

const esp_loader_protocol_ops_t *esp_loader_get_sdio_ops(void)
{
    return &unsupported_protocol_ops;
}
