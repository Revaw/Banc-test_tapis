#ifndef MODBUS_LIB_H
#define MODBUS_LIB_H

#include <Arduino.h>
#include <HardwareSerial.h>

// Fonctions Modbus utilisees par le BMS.
#define CMD_READ_HOLDING 0x03
#define CMD_WRITE_SINGLE 0x06
#define CMD_WRITE_MULTIPLE 0x10

// Sous-ensemble des registres manipules par l'application.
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

typedef void (*LoopCallback)();

struct ModbusPort
{
  HardwareSerial *serial;
  int deRePin;
  uint32_t baudRate;
};

// Callback optionnel appele pendant les temps morts d'attente serie.
void modbus_set_idle_callback(LoopCallback callback);

// Initialise le port serie et la broche DE/RE du transceiver RS485.
void modbus_port_init(ModbusPort *port, HardwareSerial *serial, int de_re_pin, uint32_t baud_rate);
void modbus_port_begin(ModbusPort *port);
void modbus_port_enable_transmit(ModbusPort *port);
void modbus_port_enable_receive(ModbusPort *port);
size_t modbus_port_write(ModbusPort *port, const uint8_t *data, size_t length);
int modbus_port_available(ModbusPort *port);
int modbus_port_read(ModbusPort *port);
void modbus_port_flush(ModbusPort *port);

// Construit une trame 0x03 au format BMS du projet tapis chauffant.
int modbus_build_read_frame(uint8_t *buffer, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count);

// Construit une trame 0x03 Modbus standard, utile pour le RS485 externe.
int modbus_build_standard_read_frame(uint8_t *buffer, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count);

// Utilitaires CRC / validation de trame.
uint16_t calculateCRC16(const uint8_t *data, size_t length);
bool modbus_frame_has_valid_crc(const uint8_t *frame, size_t frameLength);

// Transaction brute genericable pour le polling et le bridge slave.
int modbus_transaction_raw(ModbusPort *port,
                           const uint8_t *requestFrame,
                           size_t requestLength,
                           uint8_t *responseBuffer,
                           size_t responseCapacity,
                           unsigned long firstByteTimeoutMs,
                           unsigned long interByteTimeoutMs);

// Helpers de haut niveau utilises par le reste du projet.
int modbus_read_registers(ModbusPort *port, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count, uint8_t *dest_buffer);
bool modbus_write_register(ModbusPort *port, uint8_t slave_id, uint16_t reg_addr, uint16_t value);
bool modbus_write_multiple_registers(ModbusPort *port, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count, uint8_t *data);

#endif
