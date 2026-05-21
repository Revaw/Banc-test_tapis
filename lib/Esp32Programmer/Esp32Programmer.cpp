#include "Esp32Programmer.h"

#include "BancConfig.h"

namespace
{
constexpr uint8_t kEspCmdSync = 0x08;
constexpr uint8_t kSlipEnd = 0xC0;
constexpr uint8_t kSlipEsc = 0xDB;
constexpr uint8_t kSlipEscEnd = 0xDC;
constexpr uint8_t kSlipEscEsc = 0xDD;
} // namespace

Esp32Programmer::Esp32Programmer(HardwareSerial &serial, int bootDrivePin, int resetDrivePin)
    : serial_(serial), bootDrivePin_(bootDrivePin), resetDrivePin_(resetDrivePin)
{
}

void Esp32Programmer::begin()
{
  pinMode(bootDrivePin_, OUTPUT);
  pinMode(resetDrivePin_, OUTPUT);
  setBootAsserted(false);
  setResetAsserted(false);
  serial_.begin(BancSerial::kEspBootloaderBaud);
}

bool Esp32Programmer::enterBootloader()
{
  // ESP32-C3 enters ROM serial bootloader when GPIO9 is held low at reset.
  setBootAsserted(true);
  delay(10);

  setResetAsserted(true);
  delay(BancTimeouts::kBootloaderResetLowMs);

  setResetAsserted(false);
  delay(BancTimeouts::kBootloaderPostResetMs);

  drainInput(40);
  return true;
}

bool Esp32Programmer::resetIntoApplication()
{
  setBootAsserted(false);
  delay(10);

  setResetAsserted(true);
  delay(BancTimeouts::kApplicationResetMs);
  setResetAsserted(false);
  delay(BancTimeouts::kApplicationBootMs);
  return true;
}

bool Esp32Programmer::sync()
{
  uint8_t payload[36];
  payload[0] = 0x07;
  payload[1] = 0x07;
  payload[2] = 0x12;
  payload[3] = 0x20;
  for (size_t i = 4; i < sizeof(payload); ++i)
  {
    payload[i] = 0x55;
  }

  if (!writeCommand(kEspCmdSync, payload, sizeof(payload), 0))
  {
    return false;
  }

  const bool ok = readResponseForCommand(kEspCmdSync, BancTimeouts::kSyncTimeoutMs);
  setBootAsserted(false);
  return ok;
}

EspProgramResult Esp32Programmer::programFirmwareFromSd(const char *path)
{
  (void)path;

  if (!enterBootloader())
  {
    return EspProgramResult::BootloaderEntryFailed;
  }

  if (!sync())
  {
    return EspProgramResult::SyncFailed;
  }

  if (!BancOptions::kEnableSdCard)
  {
    return EspProgramResult::SdUnavailable;
  }

  if (!BancOptions::kEnableEspSerialFlasher)
  {
    return EspProgramResult::StubNotIntegrated;
  }

  // The next revision will wire this method to Espressif's
  // esp-serial-flasher library to execute FLASH_BEGIN / FLASH_DATA /
  // FLASH_END and MD5 verification.
  return EspProgramResult::StubNotIntegrated;
}

void Esp32Programmer::setBootAsserted(bool asserted)
{
  digitalWrite(bootDrivePin_,
               asserted ? BancLevels::kEspBootAssertLevel
                        : !BancLevels::kEspBootAssertLevel);
}

void Esp32Programmer::setResetAsserted(bool asserted)
{
  digitalWrite(resetDrivePin_,
               asserted ? BancLevels::kEspResetAssertLevel
                        : !BancLevels::kEspResetAssertLevel);
}

void Esp32Programmer::drainInput(unsigned long durationMs)
{
  const unsigned long deadline = millis() + durationMs;
  while (millis() < deadline)
  {
    while (serial_.available() > 0)
    {
      serial_.read();
    }
  }
}

bool Esp32Programmer::writeCommand(uint8_t command,
                                   const uint8_t *payload,
                                   uint16_t payloadLength,
                                   uint32_t checksum)
{
  uint8_t header[8];
  header[0] = 0x00;
  header[1] = command;
  header[2] = static_cast<uint8_t>(payloadLength & 0xFF);
  header[3] = static_cast<uint8_t>((payloadLength >> 8) & 0xFF);
  header[4] = static_cast<uint8_t>(checksum & 0xFF);
  header[5] = static_cast<uint8_t>((checksum >> 8) & 0xFF);
  header[6] = static_cast<uint8_t>((checksum >> 16) & 0xFF);
  header[7] = static_cast<uint8_t>((checksum >> 24) & 0xFF);

  uint8_t encoded[256];
  size_t offset = 0;
  encoded[offset++] = kSlipEnd;

  for (size_t i = 0; i < sizeof(header); ++i)
  {
    offset = slipEncodeByte(header[i], encoded, offset, sizeof(encoded));
    if (offset == 0)
    {
      return false;
    }
  }

  for (uint16_t i = 0; i < payloadLength; ++i)
  {
    offset = slipEncodeByte(payload[i], encoded, offset, sizeof(encoded));
    if (offset == 0)
    {
      return false;
    }
  }

  if (offset >= sizeof(encoded))
  {
    return false;
  }

  encoded[offset++] = kSlipEnd;
  return serial_.write(encoded, offset) == offset;
}

bool Esp32Programmer::readResponseForCommand(uint8_t expectedCommand, unsigned long timeoutMs)
{
  uint8_t packet[192];
  size_t packetLength = 0;
  bool inPacket = false;
  bool escape = false;
  const unsigned long deadline = millis() + timeoutMs;

  while (millis() < deadline)
  {
    while (serial_.available() > 0)
    {
      const int raw = serial_.read();
      if (raw < 0)
      {
        continue;
      }

      const uint8_t byteValue = static_cast<uint8_t>(raw);
      if (byteValue == kSlipEnd)
      {
        if (!inPacket)
        {
          inPacket = true;
          packetLength = 0;
          escape = false;
          continue;
        }

        if (packetLength >= 8)
        {
          const uint8_t direction = packet[0];
          const uint8_t command = packet[1];
          const uint16_t size = static_cast<uint16_t>(packet[2]) |
                                (static_cast<uint16_t>(packet[3]) << 8);

          if (direction == 0x01 && command == expectedCommand && packetLength >= (8 + size))
          {
            if (size >= 4)
            {
              return packet[8 + size - 4] == 0;
            }
            if (size >= 2)
            {
              return packet[8 + size - 2] == 0;
            }
            return true;
          }
        }

        inPacket = false;
        packetLength = 0;
        escape = false;
        continue;
      }

      if (!inPacket)
      {
        continue;
      }

      uint8_t decoded = byteValue;
      if (escape)
      {
        if (byteValue == kSlipEscEnd)
        {
          decoded = kSlipEnd;
        }
        else if (byteValue == kSlipEscEsc)
        {
          decoded = kSlipEsc;
        }
        escape = false;
      }
      else if (byteValue == kSlipEsc)
      {
        escape = true;
        continue;
      }

      if (packetLength < sizeof(packet))
      {
        packet[packetLength++] = decoded;
      }
    }
  }

  return false;
}

size_t Esp32Programmer::slipEncodeByte(uint8_t value, uint8_t *dest, size_t offset, size_t capacity)
{
  if (value == kSlipEnd)
  {
    if (offset + 2 > capacity)
    {
      return 0;
    }
    dest[offset++] = kSlipEsc;
    dest[offset++] = kSlipEscEnd;
    return offset;
  }

  if (value == kSlipEsc)
  {
    if (offset + 2 > capacity)
    {
      return 0;
    }
    dest[offset++] = kSlipEsc;
    dest[offset++] = kSlipEscEsc;
    return offset;
  }

  if (offset + 1 > capacity)
  {
    return 0;
  }

  dest[offset++] = value;
  return offset;
}

