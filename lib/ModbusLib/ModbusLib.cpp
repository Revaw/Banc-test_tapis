#include "ModbusLib.h"

namespace
{
constexpr uint8_t MODBUS_MAX_RETRIES = 3;
constexpr uint16_t MODBUS_WRITE_DELAY_MS = 350;
constexpr uint16_t AFTER_SUCCESS_DELAY_MS = 5;
constexpr uint16_t RETRY_DELAY_MS = 2;

LoopCallback modbusIdleCallback = nullptr;
HardwareSerial *modbusSerial = nullptr;
int modbusDirectionPin = -1;
} // namespace

void modbus_set_idle_callback(LoopCallback callback)
{
  modbusIdleCallback = callback;
}

void modbus_init(HardwareSerial *serial, int de_re_pin)
{
  modbusDirectionPin = de_re_pin;
  pinMode(modbusDirectionPin, OUTPUT);
  modbus_enable_receive();
  modbusSerial = serial;
}

void modbus_enable_transmit()
{
  digitalWrite(modbusDirectionPin, HIGH);
}

void modbus_enable_receive()
{
  digitalWrite(modbusDirectionPin, LOW);
}

int modbus_build_read_frame(uint8_t *buffer, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count)
{
  // Particularite du BMS: l'adresse envoyee est 0x80 + ID logique.
  buffer[0] = static_cast<uint8_t>(0x80 + slave_id);
  buffer[1] = CMD_READ_HOLDING;
  buffer[2] = static_cast<uint8_t>((start_addr >> 8) & 0xFF);
  buffer[3] = static_cast<uint8_t>(start_addr & 0xFF);
  buffer[4] = static_cast<uint8_t>((reg_count >> 8) & 0xFF);
  buffer[5] = static_cast<uint8_t>(reg_count & 0xFF);

  const uint16_t crc = calculateCRC16(buffer, 6);
  buffer[6] = static_cast<uint8_t>(crc & 0xFF);
  buffer[7] = static_cast<uint8_t>((crc >> 8) & 0xFF);

  return 8;
}

int modbus_build_standard_read_frame(uint8_t *buffer, uint8_t slave_id, uint16_t start_addr, uint16_t reg_count)
{
  buffer[0] = slave_id;
  buffer[1] = CMD_READ_HOLDING;
  buffer[2] = static_cast<uint8_t>((start_addr >> 8) & 0xFF);
  buffer[3] = static_cast<uint8_t>(start_addr & 0xFF);
  buffer[4] = static_cast<uint8_t>((reg_count >> 8) & 0xFF);
  buffer[5] = static_cast<uint8_t>(reg_count & 0xFF);

  const uint16_t crc = calculateCRC16(buffer, 6);
  buffer[6] = static_cast<uint8_t>(crc & 0xFF);
  buffer[7] = static_cast<uint8_t>((crc >> 8) & 0xFF);

  return 8;
}

uint16_t calculateCRC16(const uint8_t *data, size_t length)
{
  uint16_t crc = 0xFFFF;

  for (size_t index = 0; index < length; index++)
  {
    crc ^= data[index];
    for (uint8_t bitIndex = 0; bitIndex < 8; bitIndex++)
    {
      if ((crc & 0x0001U) != 0U)
      {
        crc >>= 1;
        crc ^= 0xA001U;
      }
      else
      {
        crc >>= 1;
      }
    }
  }

  return crc;
}

bool modbus_frame_has_valid_crc(const uint8_t *frame, size_t frameLength)
{
  if (frame == nullptr || frameLength < 4)
  {
    return false;
  }

  const uint16_t receivedCrc = static_cast<uint16_t>(frame[frameLength - 2]) |
                               static_cast<uint16_t>(frame[frameLength - 1] << 8);
  const uint16_t expectedCrc = calculateCRC16(frame, frameLength - 2);
  return receivedCrc == expectedCrc;
}

int modbus_transaction_raw(const uint8_t *requestFrame,
                           size_t requestLength,
                           uint8_t *responseBuffer,
                           size_t responseCapacity,
                           unsigned long firstByteTimeoutMs,
                           unsigned long interByteTimeoutMs)
{
  if (modbusSerial == nullptr || requestFrame == nullptr || responseBuffer == nullptr || requestLength == 0 || responseCapacity == 0)
  {
    return -1;
  }

  while (modbusSerial->available() > 0)
  {
    modbusSerial->read();
  }

  modbus_enable_transmit();
  modbusSerial->write(requestFrame, requestLength);
  modbusSerial->flush();
  delay(2);
  modbus_enable_receive();

  size_t responseLength = 0;
  unsigned long deadlineMs = millis() + firstByteTimeoutMs;

  while (millis() < deadlineMs && responseLength < responseCapacity)
  {
    if (modbusSerial->available() > 0)
    {
      responseBuffer[responseLength++] = static_cast<uint8_t>(modbusSerial->read());
      deadlineMs = millis() + interByteTimeoutMs;
      continue;
    }

    if (modbusIdleCallback != nullptr)
    {
      modbusIdleCallback();
    }

    delay(1);
  }

  if (responseLength == 0 || !modbus_frame_has_valid_crc(responseBuffer, responseLength))
  {
    return -1;
  }

  delay(AFTER_SUCCESS_DELAY_MS);
  return static_cast<int>(responseLength);
}

int modbus_read_registers(uint8_t slave_id, uint16_t start_addr, uint16_t reg_count, uint8_t *dest_buffer)
{
  uint8_t frame[8] = {0};
  uint8_t response[256] = {0};

  modbus_build_read_frame(frame, slave_id, start_addr, reg_count);

  for (uint8_t retryIndex = 0; retryIndex < MODBUS_MAX_RETRIES; retryIndex++)
  {
    const int responseLength = modbus_transaction_raw(frame,
                                                      sizeof(frame),
                                                      response,
                                                      sizeof(response),
                                                      400,
                                                      50);
    if (responseLength <= 0)
    {
      delay(RETRY_DELAY_MS);
      continue;
    }

    const int expectedLength = 5 + reg_count * 2;
    if (responseLength != expectedLength)
    {
      delay(RETRY_DELAY_MS);
      continue;
    }

    const int payloadLength = reg_count * 2;
    memcpy(dest_buffer, &response[3], payloadLength);
    return payloadLength;
  }

  return -1;
}

bool modbus_write_register(uint8_t slave_id, uint16_t reg_addr, uint16_t value)
{
  uint8_t frame[8] = {0};
  frame[0] = static_cast<uint8_t>(0x80 + slave_id);
  frame[1] = CMD_WRITE_SINGLE;
  frame[2] = static_cast<uint8_t>((reg_addr >> 8) & 0xFF);
  frame[3] = static_cast<uint8_t>(reg_addr & 0xFF);
  frame[4] = static_cast<uint8_t>((value >> 8) & 0xFF);
  frame[5] = static_cast<uint8_t>(value & 0xFF);
  const uint16_t crc = calculateCRC16(frame, 6);
  frame[6] = static_cast<uint8_t>(crc & 0xFF);
  frame[7] = static_cast<uint8_t>((crc >> 8) & 0xFF);

  for (uint8_t retryIndex = 0; retryIndex < MODBUS_MAX_RETRIES; retryIndex++)
  {
    uint8_t response[32] = {0};
    const int responseLength = modbus_transaction_raw(frame,
                                                      sizeof(frame),
                                                      response,
                                                      sizeof(response),
                                                      400,
                                                      50);
    if (responseLength == 8 &&
        response[0] == static_cast<uint8_t>(0x50 + slave_id) &&
        response[1] == frame[1] &&
        response[2] == frame[2] &&
        response[3] == frame[3] &&
        response[4] == frame[4] &&
        response[5] == frame[5])
    {
      return true;
    }

    delay(RETRY_DELAY_MS);
  }

  return false;
}

bool modbus_write_multiple_registers(uint8_t slave_id, uint16_t start_addr, uint16_t reg_count, uint8_t *data)
{
  uint8_t frame[256] = {0};
  const uint8_t byteCount = static_cast<uint8_t>(reg_count * 2);

  frame[0] = static_cast<uint8_t>(0x80 + slave_id);
  frame[1] = CMD_WRITE_MULTIPLE;
  frame[2] = static_cast<uint8_t>((start_addr >> 8) & 0xFF);
  frame[3] = static_cast<uint8_t>(start_addr & 0xFF);
  frame[4] = static_cast<uint8_t>((reg_count >> 8) & 0xFF);
  frame[5] = static_cast<uint8_t>(reg_count & 0xFF);
  memcpy(&frame[6], data, byteCount);

  int frameLength = 6 + byteCount;
  const uint16_t crc = calculateCRC16(frame, frameLength);
  frame[frameLength++] = static_cast<uint8_t>(crc & 0xFF);
  frame[frameLength++] = static_cast<uint8_t>((crc >> 8) & 0xFF);

  for (uint8_t retryIndex = 0; retryIndex < MODBUS_MAX_RETRIES; retryIndex++)
  {
    uint8_t response[32] = {0};
    const int responseLength = modbus_transaction_raw(frame,
                                                      frameLength,
                                                      response,
                                                      sizeof(response),
                                                      400,
                                                      50);
    if (responseLength == 8 &&
        response[0] == static_cast<uint8_t>(0x50 + slave_id) &&
        response[1] == CMD_WRITE_MULTIPLE &&
        response[2] == frame[2] &&
        response[3] == frame[3] &&
        response[4] == frame[4] &&
        response[5] == frame[5])
    {
      delay(MODBUS_WRITE_DELAY_MS);
      delay(AFTER_SUCCESS_DELAY_MS);
      return true;
    }

    delay(RETRY_DELAY_MS);
  }

  return false;
}

