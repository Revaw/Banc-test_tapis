#ifndef ESP32_PROGRAMMER_H
#define ESP32_PROGRAMMER_H

#include <Arduino.h>
#include <HardwareSerial.h>

enum class EspProgramResult : uint8_t
{
  Success,
  SyncFailed,
  BootloaderEntryFailed,
  SdUnavailable,
  StubNotIntegrated,
  IoError
};

class Esp32Programmer
{
public:
  Esp32Programmer(HardwareSerial &serial, int bootDrivePin, int resetDrivePin);

  void begin();
  bool enterBootloader();
  bool resetIntoApplication();
  bool sync();
  EspProgramResult programFirmwareFromSd(const char *path);

private:
  void setBootAsserted(bool asserted);
  void setResetAsserted(bool asserted);
  void drainInput(unsigned long durationMs);
  bool writeCommand(uint8_t command,
                    const uint8_t *payload,
                    uint16_t payloadLength,
                    uint32_t checksum);
  bool readResponseForCommand(uint8_t expectedCommand, unsigned long timeoutMs);
  size_t slipEncodeByte(uint8_t value, uint8_t *dest, size_t offset, size_t capacity);

  HardwareSerial &serial_;
  int bootDrivePin_;
  int resetDrivePin_;
};

#endif

