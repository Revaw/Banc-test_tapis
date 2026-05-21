#ifndef MODBUS_RTU_H
#define MODBUS_RTU_H

#include <Arduino.h>

namespace ModbusRtu
{
uint16_t calculateCrc16(const uint8_t *data, size_t length);
size_t buildReadHoldingRegisters(uint8_t *buffer,
                                 size_t capacity,
                                 uint8_t slaveId,
                                 uint16_t startAddress,
                                 uint16_t registerCount);
size_t buildWriteSingleRegister(uint8_t *buffer,
                                size_t capacity,
                                uint8_t slaveId,
                                uint16_t registerAddress,
                                uint16_t value);
bool frameHasValidCrc(const uint8_t *frame, size_t length);
} // namespace ModbusRtu

#endif

