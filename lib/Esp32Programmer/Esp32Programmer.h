/**
  ******************************************************************************
  * @file    Esp32Programmer.h
  * @brief   ESP32-C3 UART bootloader programmer interface.
  ******************************************************************************
  */

#ifndef ESP32_PROGRAMMER_H
#define ESP32_PROGRAMMER_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>
#include <HardwareSerial.h>

#include "bench_arduino_stm32_port.h"
#include "esp_loader.h"

class BenchSdCard;

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  Result of a complete ESP32-C3 programming attempt.
  */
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
  InvalidFirmwareImage,
  IoError
};

typedef void (*EspFlashProgressCallback)(uint8_t percent, void *context);
typedef void (*EspFlashStatusCallback)(const char *stage, const char *detail, void *context);

/**
  * @brief  Programs the target ESP32-C3 from a binary stored on microSD.
  *
  * The class owns the ESP UART bootloader sequence through BOOT/EN drive pins
  * and delegates the ROM protocol to the embedded esp-serial-flasher core.
  */
class Esp32Programmer
{
public:
  /**
    * @brief  Construct an ESP32-C3 programmer.
    * @param  serial UART wired to ESP32-C3 UART0.
    * @param  bootDrivePin Bench output driving ESP BOOT/GPIO9.
    * @param  resetDrivePin Bench output driving ESP EN/RESET.
    * @param  sdCard SD card wrapper used as firmware source.
    */
  Esp32Programmer(HardwareSerial &serial, int bootDrivePin, int resetDrivePin, BenchSdCard &sdCard);

  /**
    * @brief  Configure GPIOs and the low-level esp-serial-flasher port.
    */
  void begin();

  /**
    * @brief  Set optional serial sink for low-level diagnostics.
    */
  void setDebugSerial(HardwareSerial *debugSerial);

  /**
    * @brief  Register callback called with write percentage during flash.
    */
  void setProgressCallback(EspFlashProgressCallback callback, void *context);

  /**
    * @brief  Register callback called with stage/detail text.
    */
  void setStatusCallback(EspFlashStatusCallback callback, void *context);

  /**
    * @brief  Pulse BOOT/EN to request the ESP32-C3 ROM serial bootloader.
    */
  bool enterBootloader();

  /**
    * @brief  Release BOOT and reset ESP32-C3 into the flashed application.
    */
  bool resetIntoApplication();

  /**
    * @brief  Send a manual ROM sync command.
    */
  bool sync();

  /**
    * @brief  Device id of the last flashed ESP32-C3, formatted exactly like
    *         the tapis firmware DeviceIdentity (and thus the MQTT UI).
    * @note   The firmware id drops MAC byte 3 and prints a literal "00"
    *         instead (quirk kept on purpose so labels always match the UI).
    * @return true when a MAC was captured during the last flash.
    */
  bool lastDeviceIdText(char *out, size_t outLen) const;

  /**
    * @brief  Validate SD firmware file and write it to ESP32-C3 flash.
    */
  EspProgramResult programFirmwareFromSd(const char *path);

  /**
    * @brief  Prefer a pre-compressed firmware image, falling back to raw BIN.
    */
  EspProgramResult programFirmwareFromSd(const char *rawPath, const char *deflatePath);

  /**
    * @brief  Return human-readable detail for the last failure.
    */
  const char *lastErrorText() const;

  /**
    * @brief  Convert an EspProgramResult into a stable log/display string.
    */
  static const char *resultToString(EspProgramResult result);

private:
  /* Private functions -------------------------------------------------------*/
  void ensureProgrammerSerialReady();
  void releaseProgrammerSerial();
  esp_loader_error_t connectLoader();
  esp_loader_error_t increaseTransmissionRate(uint32_t baudRate);

  /* MAC captured right after loader connect, before flashing. */
  uint8_t lastMac_[6] = {0};
  bool lastMacValid_ = false;
  EspProgramResult validateMergedFirmwareImage(const char *path, uint32_t imageSize);
  EspProgramResult readDeflateHeader(const char *path,
                                     uint32_t fileSize,
                                     uint32_t *rawSize,
                                     uint32_t *compressedSize,
                                     uint8_t expectedMd5Hex[32]);
  EspProgramResult flashFromFile(const char *path, uint32_t imageSize);
  EspProgramResult flashFromFileAtBaud(const char *path, uint32_t imageSize, uint32_t baudRate);
  EspProgramResult flashDeflateFromFile(const char *path,
                                        uint32_t rawSize,
                                        uint32_t compressedSize,
                                        const uint8_t expectedMd5Hex[32]);
  EspProgramResult flashDeflateFromFileAtBaud(const char *path,
                                              uint32_t rawSize,
                                              uint32_t compressedSize,
                                              const uint8_t expectedMd5Hex[32],
                                              uint32_t baudRate);
  bool shouldRetryAtLowerBaud(EspProgramResult result) const;
  static uint32_t alignUp4(uint32_t value);
  static uint32_t readLe32(const uint8_t *data);
  static bool isHexMd5(const uint8_t md5Hex[32]);
  void reportProgress(uint8_t percent);
  void reportStatus(const char *stage, const char *detail);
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

  /* Private variables -------------------------------------------------------*/
  HardwareSerial &serial_;
  HardwareSerial *debugSerial_ = nullptr;
  int bootDrivePin_;
  int resetDrivePin_;
  BenchSdCard &sdCard_;
  bench_arduino_stm32_port_t loaderPort_ = {};
  esp_loader_t loader_ = {};
  EspFlashProgressCallback progressCallback_ = nullptr;
  void *progressContext_ = nullptr;
  EspFlashStatusCallback statusCallback_ = nullptr;
  void *statusContext_ = nullptr;
  String lastErrorText_;
  uint8_t lastProgressPercent_ = 0;
};

#endif
