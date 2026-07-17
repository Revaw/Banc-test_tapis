#include "bench_arduino_stm32_port.h"

#include "BancConfig.h"

namespace
{
void drivePin(int pin, bool asserted, bool assertHigh)
{
  digitalWrite(pin, asserted == assertHigh ? HIGH : LOW);
}

void startSerialTransport(bench_arduino_stm32_port_t *port)
{
  if (port == nullptr || port->serial == nullptr)
  {
    return;
  }

  const bool serialIsDebug = port->serial == port->debug_serial;
  if (port->shares_debug_port && !serialIsDebug &&
      port->debug_serial != nullptr && !port->debug_serial_suspended)
  {
    port->debug_serial->flush();
    port->debug_serial->end();
    port->debug_serial_suspended = true;
  }

  if (!port->serial_active)
  {
    if (!serialIsDebug)
    {
      port->serial->begin(port->baud_rate);
    }
    port->serial_active = true;
  }
}

void stopSerialTransport(bench_arduino_stm32_port_t *port)
{
  if (port == nullptr)
  {
    return;
  }

  const bool serialIsDebug = port->serial == port->debug_serial;
  if (port->serial != nullptr && port->serial_active && !serialIsDebug)
  {
    port->serial->flush();
    port->serial->end();
    port->serial_active = false;
  }

  if (port->shares_debug_port && port->debug_serial != nullptr && port->debug_serial_suspended)
  {
    port->debug_serial->begin(port->debug_baud_rate);
    port->debug_serial_suspended = false;
  }
}
} // namespace

void bench_arduino_stm32_port_configure(bench_arduino_stm32_port_t *port,
                                        HardwareSerial *serial,
                                        HardwareSerial *debug_serial,
                                        uint32_t baud_rate,
                                        uint32_t debug_baud_rate,
                                        int boot_drive_pin,
                                        int reset_drive_pin,
                                        bool boot_assert_high,
                                        bool reset_assert_high,
                                        bool shares_debug_port)
{
  if (port == nullptr)
  {
    return;
  }

  memset(port, 0, sizeof(*port));
  port->port.ops = &bench_arduino_stm32_uart_ops;
  port->serial = serial;
  port->debug_serial = debug_serial;
  port->baud_rate = baud_rate;
  port->debug_baud_rate = debug_baud_rate;
  port->boot_drive_pin = boot_drive_pin;
  port->reset_drive_pin = reset_drive_pin;
  port->boot_assert_high = boot_assert_high;
  port->reset_assert_high = reset_assert_high;
  port->shares_debug_port = shares_debug_port;
}

void bench_arduino_stm32_port_acquire(bench_arduino_stm32_port_t *port)
{
  startSerialTransport(port);
}

void bench_arduino_stm32_port_release(bench_arduino_stm32_port_t *port)
{
  stopSerialTransport(port);
}

static esp_loader_error_t bench_port_init(esp_loader_port_t *base)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  startSerialTransport(port);
  return ESP_LOADER_SUCCESS;
}

static void bench_port_deinit(esp_loader_port_t *base)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  stopSerialTransport(port);
}

static void bench_uart_enter_bootloader(esp_loader_port_t *base)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  startSerialTransport(port);

  while (port->serial != nullptr && port->serial->available() > 0)
  {
    port->serial->read();
  }

  drivePin(port->boot_drive_pin, true, port->boot_assert_high);
  delay(10);

  drivePin(port->reset_drive_pin, true, port->reset_assert_high);
  delay(BancTimeouts::kBootloaderResetLowMs);

  drivePin(port->reset_drive_pin, false, port->reset_assert_high);
  delay(BancTimeouts::kBootloaderPostResetMs);

  while (port->serial != nullptr && port->serial->available() > 0)
  {
    port->serial->read();
  }
}

static void bench_uart_reset_target(esp_loader_port_t *base)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  drivePin(port->boot_drive_pin, false, port->boot_assert_high);
  delay(10);
  drivePin(port->reset_drive_pin, true, port->reset_assert_high);
  delay(BancTimeouts::kApplicationResetMs);
  drivePin(port->reset_drive_pin, false, port->reset_assert_high);
}

static void bench_uart_start_timer(esp_loader_port_t *base, uint32_t ms)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  port->time_end_ms = millis() + ms;
}

static uint32_t bench_uart_remaining_time(esp_loader_port_t *base)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  const int32_t remaining = static_cast<int32_t>(port->time_end_ms - millis());
  return remaining > 0 ? static_cast<uint32_t>(remaining) : 0;
}

static void bench_uart_delay_ms(esp_loader_port_t *base, uint32_t ms)
{
  (void)base;
  delay(ms);
}

static void bench_uart_debug_print(esp_loader_port_t *base, const char *str)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  if (port->debug_serial == nullptr || port->shares_debug_port)
  {
    return;
  }

  port->debug_serial->print("[ESF] ");
  port->debug_serial->println(str);
}

static esp_loader_error_t bench_uart_change_rate(esp_loader_port_t *base, uint32_t baudrate)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  if (port->serial == nullptr)
  {
    return ESP_LOADER_ERROR_FAIL;
  }

  const bool serialIsDebug = port->serial == port->debug_serial;
  port->serial->flush();
  port->baud_rate = baudrate;
  if (!serialIsDebug)
  {
    port->serial->end();
  }
  port->serial->begin(port->baud_rate);
  port->serial_active = true;
  return ESP_LOADER_SUCCESS;
}

static esp_loader_error_t bench_uart_write(esp_loader_port_t *base,
                                           const uint8_t *data,
                                           uint16_t size,
                                           uint32_t timeout)
{
  (void)timeout;
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  if (port->serial == nullptr)
  {
    return ESP_LOADER_ERROR_FAIL;
  }

  const size_t written = port->serial->write(data, size);
  port->serial->flush();
  return written == size ? ESP_LOADER_SUCCESS : ESP_LOADER_ERROR_FAIL;
}

static esp_loader_error_t bench_uart_read(esp_loader_port_t *base,
                                          uint8_t *data,
                                          uint16_t size,
                                          uint32_t timeout)
{
  bench_arduino_stm32_port_t *port = container_of(base, bench_arduino_stm32_port_t, port);
  if (port->serial == nullptr)
  {
    return ESP_LOADER_ERROR_FAIL;
  }

  const uint32_t startMs = millis();
  uint16_t received = 0;
  while (received < size)
  {
    while (port->serial->available() > 0 && received < size)
    {
      const int value = port->serial->read();
      if (value >= 0)
      {
        data[received++] = static_cast<uint8_t>(value);
      }
    }

    if (received >= size)
    {
      return ESP_LOADER_SUCCESS;
    }

    if (timeout == 0 || static_cast<uint32_t>(millis() - startMs) >= timeout)
    {
      return ESP_LOADER_ERROR_TIMEOUT;
    }

    delay(1);
  }

  return ESP_LOADER_SUCCESS;
}

const esp_loader_port_ops_t bench_arduino_stm32_uart_ops = {
    .init = bench_port_init,
    .deinit = bench_port_deinit,
    .enter_bootloader = bench_uart_enter_bootloader,
    .reset_target = bench_uart_reset_target,
    .start_timer = bench_uart_start_timer,
    .remaining_time = bench_uart_remaining_time,
    .delay_ms = bench_uart_delay_ms,
    .debug_print = bench_uart_debug_print,
    .change_transmission_rate = bench_uart_change_rate,
    .write = bench_uart_write,
    .read = bench_uart_read,
    .spi_set_cs = nullptr,
    .sdio_write = nullptr,
    .sdio_read = nullptr,
    .sdio_card_init = nullptr,
};
