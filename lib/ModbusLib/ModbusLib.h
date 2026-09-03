/**
  ******************************************************************************
  * @file    ModbusLib.h
  * @brief   Modbus RTU helpers for BMS and external RS485 bench ports.
  ******************************************************************************
  */

#ifndef MODBUS_LIB_H
#define MODBUS_LIB_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>
#include <HardwareSerial.h>

/* Exported constants --------------------------------------------------------*/
/** Modbus function codes used by the tapis BMS protocol. */
#define CMD_READ_HOLDING 0x03
#define CMD_WRITE_SINGLE 0x06
#define CMD_WRITE_MULTIPLE 0x10

/** Subset of BMS registers used by the bench and tapis firmware. */
#define REG_TOTAL_VOLTAGE 0x38
#define REG_CURRENT 0x39
#define REG_SOC 0x3A
#define REG_LIMITS_START 0x0140
#define REG_CELL_COUNT 0x3C
#define REG_MAX_CELL_VOLTAGE 0x3E
#define REG_MIN_CELL_VOLTAGE 0x40
#define REG_CELL_V_DIFF 0x42
#define REG_MAX_CELL_TEMP 0x43
#define REG_MIN_CELL_TEMP 0x45
#define REG_CHARGE_MOSFET 0x52
#define REG_DISCHARGE_MOSFET 0x53
#define REG_SERIAL_NUMBER_START 0x018D
#define REG_SERIAL_NUMBER_COUNT 14
#define REG_WAKE_UP_SOURCE 0x6B

/* Exported types ------------------------------------------------------------*/
typedef void (*LoopCallback)();

/**
  * @brief  Runtime binding for one half-duplex RS485 port.
  */
struct ModbusPort
{
  HardwareSerial *serial;
  int deRePin;
  uint32_t baudRate;
  // Emetteur alternatif (ex: SoftwareSerial) quand le pin TX cable n a pas
  // de fonction USART. La reception reste sur `serial`.
  Stream *txOverride;
};

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  Register an optional idle callback during serial wait periods.
  */
void modbus_set_idle_callback(LoopCallback callback);

/**
  * @brief  Bind UART, DE/RE pin and baud rate to a ModbusPort instance.
  */
void modbus_port_init(ModbusPort *port, HardwareSerial *serial, int de_re_pin, uint32_t baud_rate);

/**
  * @brief  Initialize GPIO/UART resources for a ModbusPort.
  */
void modbus_port_begin(ModbusPort *port);

/**
  * @brief  Route transmissions through an alternate stream (soft TX).
  */
void modbus_port_set_tx_override(ModbusPort *port, Stream *txStream);

/**
  * @brief  Enable RS485 transmit direction.
  */
void modbus_port_enable_transmit(ModbusPort *port);

/**
  * @brief  Enable RS485 receive direction.
  */
void modbus_port_enable_receive(ModbusPort *port);

/**
  * @brief  Write bytes and automatically return the transceiver to receive.
  */
size_t modbus_port_write(ModbusPort *port, const uint8_t *data, size_t length);

/**
  * @brief  Return available received byte count.
  */
int modbus_port_available(ModbusPort *port);

/**
  * @brief  Read one received byte.
  */
int modbus_port_read(ModbusPort *port);

/**
  * @brief  Flush pending UART transmission.
  */
void modbus_port_flush(ModbusPort *port);

/**
  * @brief  Build a 0x03 read frame using tapis BMS address convention.
  */
int modbus_build_read_frame(uint8_t *buffer, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count);

/**
  * @brief  Build a standard Modbus RTU 0x03 read frame.
  */
int modbus_build_standard_read_frame(uint8_t *buffer, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count);

/**
  * @brief  Calculate Modbus RTU CRC16.
  */
uint16_t calculateCRC16(const uint8_t *data, size_t length);

/**
  * @brief  Validate frame CRC.
  */
bool modbus_frame_has_valid_crc(const uint8_t *frame, size_t frameLength);

/**
  * @brief  Execute a generic request/response Modbus transaction.
  */
int modbus_transaction_raw(ModbusPort *port,
                           const uint8_t *requestFrame,
                           size_t requestLength,
                           uint8_t *responseBuffer,
                           size_t responseCapacity,
                           unsigned long firstByteTimeoutMs,
                           unsigned long interByteTimeoutMs);

/**
  * @brief  Read BMS registers using tapis address convention.
  */
int modbus_read_registers(ModbusPort *port, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count, uint8_t *dest_buffer);

/**
  * @brief  Write one BMS register using tapis address convention.
  */
bool modbus_write_register(ModbusPort *port, uint8_t slave_id, uint16_t reg_addr, uint16_t value);

/**
  * @brief  Write multiple BMS registers using tapis address convention.
  */
bool modbus_write_multiple_registers(ModbusPort *port, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count, uint8_t *data);

#endif
