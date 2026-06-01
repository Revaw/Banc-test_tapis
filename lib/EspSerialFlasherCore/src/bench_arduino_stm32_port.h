#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>

#include "esp_loader_io.h"

typedef struct {
    esp_loader_port_t port;
    HardwareSerial *serial;
    HardwareSerial *debug_serial;
    uint32_t baud_rate;
    uint32_t debug_baud_rate;
    int boot_drive_pin;
    int reset_drive_pin;
    bool boot_assert_high;
    bool reset_assert_high;
    bool shares_debug_port;
    bool debug_serial_suspended;
    bool serial_active;
    uint32_t time_end_ms;
} bench_arduino_stm32_port_t;

extern const esp_loader_port_ops_t bench_arduino_stm32_uart_ops;

void bench_arduino_stm32_port_configure(bench_arduino_stm32_port_t *port,
                                        HardwareSerial *serial,
                                        HardwareSerial *debug_serial,
                                        uint32_t baud_rate,
                                        uint32_t debug_baud_rate,
                                        int boot_drive_pin,
                                        int reset_drive_pin,
                                        bool boot_assert_high,
                                        bool reset_assert_high,
                                        bool shares_debug_port);

void bench_arduino_stm32_port_acquire(bench_arduino_stm32_port_t *port);
void bench_arduino_stm32_port_release(bench_arduino_stm32_port_t *port);
