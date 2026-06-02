#ifndef ESP32_PROGRAMMER_H
#define ESP32_PROGRAMMER_H

#include <Arduino.h>
#include <HardwareSerial.h>

#include "bench_arduino_stm32_port.h"
#include "esp_loader.h"

class BenchSdCard;

enum class EspProgramResult : uint8_t
{
  Success,
  SyncFailed,
  BootloaderEntryFailed,
  SdUnavailable,
  FirmwareMissing,
  FileOpenFailed,
  FileReadFailed,
  StubNotIntegrated,
  FlashStartFailed,
  FlashWriteFailed,
  FlashVerifyFailed,
  IoError
};

typedef void (*EspFlashProgressCallback)(uint8_t percent, void *context);

class Esp32Programmer
{
public:
  Esp32Programmer(HardwareSerial &serial, int bootDrivePin, int resetDrivePin, BenchSdCard &sdCard);

  void begin();
  void setDebugSerial(HardwareSerial *debugSerial);
  void setProgressCallback(EspFlashProgressCallback callback, void *context);
  bool enterBootloader();
  bool resetIntoApplication();
  bool sync();
  EspProgramResult programFirmwareFromSd(const char *path);
  const char *lastErrorText() const;
  static const char *resultToString(EspProgramResult result);

private:
  void ensureProgrammerSerialReady();
  void releaseProgrammerSerial();
  esp_loader_error_t connectLoader();
  EspProgramResult flashFromFile(const char *path, uint32_t imageSize);
  static uint32_t alignUp4(uint32_t value);
  void reportProgress(uint8_t percent);
  void setLastError(const char *text);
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
  HardwareSerial *debugSerial_ = nullptr;
  int bootDrivePin_;
  int resetDrivePin_;
  BenchSdCard &sdCard_;
  bench_arduino_stm32_port_t loaderPort_ = {};
  esp_loader_t loader_ = {};
  EspFlashProgressCallback progressCallback_ = nullptr;
  void *progressContext_ = nullptr;
  String lastErrorText_;
  uint8_t lastProgressPercent_ = 0;
};

#endif
