#include "ModbusRtu.h"

namespace ModbusRtu
{
uint16_t calculateCrc16(const uint8_t *data, size_t length)
{
  uint16_t crc = 0xFFFF;

  for (size_t i = 0; i < length; ++i)
  {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit)
    {
      if (crc & 0x0001)
      {
        crc >>= 1;
        crc ^= 0xA001;
      }
      else
      {
        crc >>= 1;
      }
    }
  }

  return crc;
}

size_t buildReadHoldingRegisters(uint8_t *buffer,
                                 size_t capacity,
                                 uint8_t slaveId,
                                 uint16_t startAddress,
                                 uint16_t registerCount)
{
  if (capacity < 8)
  {
    return 0;
  }

  buffer[0] = slaveId;
  buffer[1] = 0x03;
  buffer[2] = static_cast<uint8_t>((startAddress >> 8) & 0xFF);
  buffer[3] = static_cast<uint8_t>(startAddress & 0xFF);
  buffer[4] = static_cast<uint8_t>((registerCount >> 8) & 0xFF);
  buffer[5] = static_cast<uint8_t>(registerCount & 0xFF);

  const uint16_t crc = calculateCrc16(buffer, 6);
  buffer[6] = static_cast<uint8_t>(crc & 0xFF);
  buffer[7] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  return 8;
}

size_t buildWriteSingleRegister(uint8_t *buffer,
                                size_t capacity,
                                uint8_t slaveId,
                                uint16_t registerAddress,
                                uint16_t value)
{
  if (capacity < 8)
  {
    return 0;
  }

  buffer[0] = slaveId;
  buffer[1] = 0x06;
  buffer[2] = static_cast<uint8_t>((registerAddress >> 8) & 0xFF);
  buffer[3] = static_cast<uint8_t>(registerAddress & 0xFF);
  buffer[4] = static_cast<uint8_t>((value >> 8) & 0xFF);
  buffer[5] = static_cast<uint8_t>(value & 0xFF);

  const uint16_t crc = calculateCrc16(buffer, 6);
  buffer[6] = static_cast<uint8_t>(crc & 0xFF);
  buffer[7] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  return 8;
}

bool frameHasValidCrc(const uint8_t *frame, size_t length)
{
  if (length < 4)
  {
    return false;
  }

  const uint16_t expected = calculateCrc16(frame, length - 2);
  const uint16_t received = static_cast<uint16_t>(frame[length - 2]) |
                            (static_cast<uint16_t>(frame[length - 1]) << 8);
  return expected == received;
}
} // namespace ModbusRtu

