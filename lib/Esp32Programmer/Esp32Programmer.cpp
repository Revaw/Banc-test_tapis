#include "Esp32Programmer.h"

#include "BancConfig.h"
#include "BenchSdCard.h"

namespace
{
constexpr uint8_t kEspCmdSync = 0x08;
constexpr uint8_t kSlipEnd = 0xC0;
constexpr uint8_t kSlipEsc = 0xDB;
constexpr uint8_t kSlipEscEnd = 0xDC;
constexpr uint8_t kSlipEscEsc = 0xDD;
constexpr uint32_t kDeflateHeaderSize = 44U;
constexpr uint8_t kDeflateMagic[4] = {'B', 'Z', 'F', '1'};
} // namespace

Esp32Programmer::Esp32Programmer(HardwareSerial &serial, int bootDrivePin, int resetDrivePin, BenchSdCard &sdCard)
    : serial_(serial), bootDrivePin_(bootDrivePin), resetDrivePin_(resetDrivePin), sdCard_(sdCard)
{
}

void Esp32Programmer::begin()
{
  pinMode(bootDrivePin_, OUTPUT);
  pinMode(resetDrivePin_, OUTPUT);
  setBootAsserted(false);
  setResetAsserted(false);

  bench_arduino_stm32_port_configure(&loaderPort_,
                                     &serial_,
                                     debugSerial_,
                                     BancSerial::kEspBootloaderBaud,
                                     BancSerial::kDebugBaud,
                                     bootDrivePin_,
                                     resetDrivePin_,
                                     BancLevels::kEspBootAssertLevel == HIGH,
                                     BancLevels::kEspResetAssertLevel == HIGH,
                                     BancPins::kEspUartTx == PA_9 && BancPins::kEspUartRx == PA_10);

  if (!(BancPins::kEspUartTx == PA_9 && BancPins::kEspUartRx == PA_10))
  {
    serial_.begin(BancSerial::kEspBootloaderBaud);
  }
}

void Esp32Programmer::setDebugSerial(HardwareSerial *debugSerial)
{
  debugSerial_ = debugSerial;
}

void Esp32Programmer::setProgressCallback(EspFlashProgressCallback callback, void *context)
{
  progressCallback_ = callback;
  progressContext_ = context;
}

void Esp32Programmer::setStatusCallback(EspFlashStatusCallback callback, void *context)
{
  statusCallback_ = callback;
  statusContext_ = context;
}

bool Esp32Programmer::enterBootloader()
{
  reportStatus("BOOT", "enter bootloader");
  ensureProgrammerSerialReady();

  // ESP32-C3 enters ROM serial bootloader when GPIO9 is held low at reset.
  setBootAsserted(true);
  delay(10);

  setResetAsserted(true);
  delay(BancTimeouts::kBootloaderResetLowMs);

  setResetAsserted(false);
  delay(BancTimeouts::kBootloaderPostResetMs);

  drainInput(40);
  reportStatus("BOOT", "bootloader pulse sent");
  releaseProgrammerSerial();
  return true;
}

bool Esp32Programmer::resetIntoApplication()
{
  reportStatus("BOOT", "reset application");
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
  reportStatus("SYNC", "manual sync");
  ensureProgrammerSerialReady();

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
  releaseProgrammerSerial();
  return ok;
}

EspProgramResult Esp32Programmer::programFirmwareFromSd(const char *path)
{
  return programFirmwareFromSd(path, nullptr);
}

EspProgramResult Esp32Programmer::programFirmwareFromSd(const char *rawPath, const char *deflatePath)
{
  reportProgress(0);
  setLastError("");
  reportStatus("CHECK", "validate sd");

  if (!BancOptions::kEnableSdCard)
  {
    setLastError("SD disabled");
    return EspProgramResult::SdUnavailable;
  }

  if (deflatePath != nullptr)
  {
    uint32_t deflateFileSize = 0;
    const BenchSdResult deflateStat = sdCard_.statFile(deflatePath, &deflateFileSize);
    if (deflateStat == BenchSdResult::Ok)
    {
      uint32_t rawSize = 0;
      uint32_t compressedSize = 0;
      uint8_t expectedMd5Hex[32] = {0};
      const EspProgramResult headerResult =
          readDeflateHeader(deflatePath, deflateFileSize, &rawSize, &compressedSize, expectedMd5Hex);
      if (headerResult != EspProgramResult::Success)
      {
        return headerResult;
      }

      char detail[56];
      snprintf(detail,
               sizeof(detail),
               "deflate %lu/%lu",
               static_cast<unsigned long>(compressedSize),
               static_cast<unsigned long>(rawSize));
      reportStatus("BIN", detail);
      reportProgress(1);

      if (!BancOptions::kEnableEspSerialFlasher)
      {
        setLastError("serial flasher disabled");
        reportStatus("CHECK", "serial flasher disabled");
        return EspProgramResult::StubNotIntegrated;
      }

      reportStatus("FLOW", "enter flashDeflate");
      return flashDeflateFromFile(deflatePath, rawSize, compressedSize, expectedMd5Hex);
    }

    if (deflateStat == BenchSdResult::CardMissing)
    {
      setLastError("microSD missing");
      reportStatus("CHECK", "microSD missing");
      return EspProgramResult::SdUnavailable;
    }

    reportStatus("BIN", "no deflate image");
  }

  uint32_t imageSize = 0;
  const BenchSdResult sdResult = sdCard_.statFile(rawPath, &imageSize);
  if (sdResult == BenchSdResult::CardMissing)
  {
    setLastError("microSD missing");
    reportStatus("CHECK", "microSD missing");
    return EspProgramResult::SdUnavailable;
  }

  if (sdResult != BenchSdResult::Ok)
  {
    setLastError("firmware BIN missing");
    reportStatus("CHECK", "firmware missing");
    return EspProgramResult::FirmwareMissing;
  }

  if (imageSize == 0)
  {
    setLastError("firmware BIN empty");
    reportStatus("CHECK", "firmware empty");
    return EspProgramResult::FirmwareMissing;
  }

  char detail[48];
  snprintf(detail, sizeof(detail), "bin size %lu", static_cast<unsigned long>(imageSize));
  reportStatus("CHECK", detail);
  reportProgress(1);

  const EspProgramResult imageResult = validateMergedFirmwareImage(rawPath, imageSize);
  if (imageResult != EspProgramResult::Success)
  {
    return imageResult;
  }

  if (!BancOptions::kEnableEspSerialFlasher)
  {
    setLastError("serial flasher disabled");
    reportStatus("CHECK", "serial flasher disabled");
    return EspProgramResult::StubNotIntegrated;
  }

  reportStatus("FLOW", "enter flashFromFile");
  return flashFromFile(rawPath, imageSize);
}

EspProgramResult Esp32Programmer::validateMergedFirmwareImage(const char *path, uint32_t imageSize)
{
  static constexpr uint32_t kPartitionTableOffset = 0x8000U;
  static constexpr uint32_t kApplicationOffset = 0x10000U;
  static constexpr uint8_t kEspImageMagic = 0xE9U;

  if (imageSize <= (kApplicationOffset + 1U))
  {
    setLastError("firmware.bin too small for merged image");
    reportStatus("BIN", "too small for merged");
    return EspProgramResult::InvalidFirmwareImage;
  }

  FIL file = {};
  const BenchSdResult openResult = sdCard_.openFile(path, &file);
  if (openResult != BenchSdResult::Ok)
  {
    setLastError(openResult == BenchSdResult::CardMissing ? "microSD missing"
                                                          : "failed to open BIN");
    reportStatus("BIN", lastErrorText());
    return openResult == BenchSdResult::CardMissing ? EspProgramResult::SdUnavailable
                                                    : EspProgramResult::FileOpenFailed;
  }

  uint8_t header[2] = {0};
  UINT bytesRead = 0;
  EspProgramResult result = EspProgramResult::Success;

  if (f_lseek(&file, 0U) != FR_OK ||
      f_read(&file, header, 1U, &bytesRead) != FR_OK ||
      bytesRead != 1U ||
      header[0] != kEspImageMagic)
  {
    setLastError("missing ESP bootloader at 0x0000");
    reportStatus("BIN", "no bootloader at 0x0000");
    result = EspProgramResult::InvalidFirmwareImage;
  }
  else if (f_lseek(&file, kPartitionTableOffset) != FR_OK ||
           f_read(&file, header, 2U, &bytesRead) != FR_OK ||
           bytesRead != 2U ||
           header[0] != 0xAAU ||
           header[1] != 0x50U)
  {
    setLastError("missing partition table at 0x8000");
    reportStatus("BIN", "no partition at 0x8000");
    result = EspProgramResult::InvalidFirmwareImage;
  }
  else if (f_lseek(&file, kApplicationOffset) != FR_OK ||
           f_read(&file, header, 1U, &bytesRead) != FR_OK ||
           bytesRead != 1U ||
           header[0] != kEspImageMagic)
  {
    setLastError("firmware.bin is not merged flash image");
    reportStatus("BIN", "no app at 0x10000");
    result = EspProgramResult::InvalidFirmwareImage;
  }
  else
  {
    reportStatus("BIN", "merged image ok");
  }

  sdCard_.closeFile(&file);
  return result;
}

EspProgramResult Esp32Programmer::readDeflateHeader(const char *path,
                                                    uint32_t fileSize,
                                                    uint32_t *rawSize,
                                                    uint32_t *compressedSize,
                                                    uint8_t expectedMd5Hex[32])
{
  if (rawSize == nullptr || compressedSize == nullptr || expectedMd5Hex == nullptr)
  {
    setLastError("invalid deflate header parameter");
    return EspProgramResult::InvalidFirmwareImage;
  }

  if (fileSize <= kDeflateHeaderSize)
  {
    setLastError("firmware.z too small");
    reportStatus("BIN", "deflate too small");
    return EspProgramResult::InvalidFirmwareImage;
  }

  FIL file = {};
  const BenchSdResult openResult = sdCard_.openFile(path, &file);
  if (openResult != BenchSdResult::Ok)
  {
    setLastError(openResult == BenchSdResult::CardMissing ? "microSD missing"
                                                          : "failed to open firmware.z");
    reportStatus("BIN", lastErrorText());
    return openResult == BenchSdResult::CardMissing ? EspProgramResult::SdUnavailable
                                                    : EspProgramResult::FileOpenFailed;
  }

  uint8_t header[kDeflateHeaderSize] = {0};
  size_t bytesRead = 0;
  const BenchSdResult readResult = sdCard_.readFile(&file, header, sizeof(header), &bytesRead);
  sdCard_.closeFile(&file);
  if (readResult != BenchSdResult::Ok || bytesRead != sizeof(header))
  {
    setLastError("failed to read firmware.z header");
    reportStatus("BIN", "deflate header read fail");
    return EspProgramResult::FileReadFailed;
  }

  if (memcmp(header, kDeflateMagic, sizeof(kDeflateMagic)) != 0)
  {
    setLastError("invalid firmware.z magic");
    reportStatus("BIN", "deflate bad magic");
    return EspProgramResult::InvalidFirmwareImage;
  }

  *rawSize = readLe32(&header[4]);
  *compressedSize = readLe32(&header[8]);
  memcpy(expectedMd5Hex, &header[12], 32);

  if (*rawSize <= 0x10000U || *compressedSize == 0U ||
      *compressedSize != (fileSize - kDeflateHeaderSize) ||
      !isHexMd5(expectedMd5Hex))
  {
    setLastError("invalid firmware.z metadata");
    reportStatus("BIN", "deflate bad metadata");
    return EspProgramResult::InvalidFirmwareImage;
  }

  reportStatus("BIN", "deflate header ok");
  return EspProgramResult::Success;
}

void Esp32Programmer::ensureProgrammerSerialReady()
{
  bench_arduino_stm32_port_acquire(&loaderPort_);
}

void Esp32Programmer::releaseProgrammerSerial()
{
  bench_arduino_stm32_port_release(&loaderPort_);
}

esp_loader_error_t Esp32Programmer::connectLoader()
{
  esp_loader_connect_args_t connectArgs = {
      .sync_timeout = BancTimeouts::kSyncTimeoutMs,
      .trials = 3,
  };
  reportStatus("ROM", "init uart");
  const esp_loader_error_t initResult = esp_loader_init_uart(&loader_, &loaderPort_.port);
  if (initResult != ESP_LOADER_SUCCESS)
  {
    char errorDetail[40];
    snprintf(errorDetail, sizeof(errorDetail), "init uart err=%d", static_cast<int>(initResult));
    reportStatus("ROM", errorDetail);
    return initResult;
  }
  reportStatus("ROM", "uart ok");
  if (BancOptions::kUseEspFlasherStub)
  {
    reportStatus("STUB", "connect + upload");
    return esp_loader_connect_with_stub(&loader_, &connectArgs);
  }

  reportStatus("ROM", "connect");
  return esp_loader_connect(&loader_, &connectArgs);
}

esp_loader_error_t Esp32Programmer::increaseTransmissionRate(uint32_t baudRate)
{
  if (baudRate <= BancSerial::kEspBootloaderBaud)
  {
    reportStatus("BAUD", "keep 115200");
    return ESP_LOADER_SUCCESS;
  }

  char detail[32];
  snprintf(detail, sizeof(detail), "set %lu", static_cast<unsigned long>(baudRate));
  reportStatus("BAUD", detail);

  const esp_loader_error_t result = BancOptions::kUseEspFlasherStub
                                        ? esp_loader_change_transmission_rate_stub(&loader_,
                                                                                   BancSerial::kEspBootloaderBaud,
                                                                                   baudRate)
                                        : esp_loader_change_transmission_rate(&loader_,
                                                                              baudRate);
  if (result != ESP_LOADER_SUCCESS)
  {
    snprintf(detail, sizeof(detail), "baud err=%d", static_cast<int>(result));
    reportStatus("BAUD", detail);
  }
  else
  {
    snprintf(detail, sizeof(detail), "ok %lu", static_cast<unsigned long>(baudRate));
    reportStatus("BAUD", detail);
  }

  return result;
}

EspProgramResult Esp32Programmer::flashFromFile(const char *path, uint32_t imageSize)
{
  const uint32_t baudCandidates[] = {
      BancSerial::kEspFlashBaud,
      BancSerial::kEspFallbackFlashBaud,
      BancSerial::kEspSafeFlashBaud,
      BancSerial::kEspLastResortFlashBaud,
      BancSerial::kEspBootloaderBaud,
  };

  EspProgramResult lastResult = EspProgramResult::IoError;
  uint32_t lastBaud = 0;

  for (uint8_t i = 0; i < (sizeof(baudCandidates) / sizeof(baudCandidates[0])); ++i)
  {
    const uint32_t baudRate = baudCandidates[i];
    if (baudRate == 0 || baudRate == lastBaud)
    {
      continue;
    }

    char detail[32];
    snprintf(detail, sizeof(detail), "try %lu", static_cast<unsigned long>(baudRate));
    reportStatus("BAUD", detail);

    lastResult = flashFromFileAtBaud(path, imageSize, baudRate);
    if (lastResult == EspProgramResult::Success)
    {
      return lastResult;
    }

    if (!shouldRetryAtLowerBaud(lastResult))
    {
      return lastResult;
    }

    lastBaud = baudRate;
    delay(250);
  }

  return lastResult;
}

EspProgramResult Esp32Programmer::flashFromFileAtBaud(const char *path, uint32_t imageSize, uint32_t baudRate)
{
  FIL file = {};
  bool fileOpen = false;

  EspProgramResult result = EspProgramResult::IoError;

  do
  {
    loaderPort_.baud_rate = BancSerial::kEspBootloaderBaud;
    reportStatus("ROM", "enter loader");
    reportProgress(2);
    const esp_loader_error_t connectResult = connectLoader();
    if (connectResult == ESP_LOADER_ERROR_TIMEOUT)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "sync timeout err=%d", static_cast<int>(connectResult));
      setLastError("bootloader sync timeout");
      reportStatus("ROM", errorDetail);
      result = EspProgramResult::SyncFailed;
      break;
    }
    if (connectResult != ESP_LOADER_SUCCESS)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "connect failed err=%d", static_cast<int>(connectResult));
      setLastError("bootloader connect failed");
      reportStatus(BancOptions::kUseEspFlasherStub ? "STUB" : "ROM", errorDetail);
      result = EspProgramResult::BootloaderEntryFailed;
      break;
    }

    reportStatus(BancOptions::kUseEspFlasherStub ? "STUB" : "ROM", "connected");
    reportProgress(6);

    lastMacValid_ = false;
    if (esp_loader_read_mac(&loader_, lastMac_) == ESP_LOADER_SUCCESS)
    {
      lastMacValid_ = true;
      char deviceIdText[16];
      lastDeviceIdText(deviceIdText, sizeof(deviceIdText));
      reportStatus("MAC", deviceIdText);
    }

    const esp_loader_error_t baudResult = increaseTransmissionRate(baudRate);
    if (baudResult != ESP_LOADER_SUCCESS)
    {
      setLastError("baud change failed");
      result = EspProgramResult::BootloaderEntryFailed;
      break;
    }

    reportStatus("FILE", "open firmware");
    const BenchSdResult openResult = sdCard_.openFile(path, &file);
    if (openResult != BenchSdResult::Ok)
    {
      setLastError(openResult == BenchSdResult::CardMissing ? "microSD missing"
                                                            : "failed to open BIN");
      reportStatus("FILE", lastErrorText());
      result = openResult == BenchSdResult::CardMissing ? EspProgramResult::SdUnavailable
                                                        : EspProgramResult::FileOpenFailed;
      break;
    }
    fileOpen = true;

    constexpr uint32_t kFlashOffset = 0x00000000U;
    constexpr uint32_t kFlashBlockSize = BancOptions::kUseEspFlasherStub ? 4096U : 1024U;
    uint8_t payload[kFlashBlockSize] = {0};

    esp_loader_flash_cfg_t flashConfig = {
        .offset = kFlashOffset,
        .image_size = alignUp4(imageSize),
        .block_size = kFlashBlockSize,
        .skip_verify = false,
    };

    reportStatus("ERASE", "prepare flash");
    reportProgress(8);
    const esp_loader_error_t startResult = esp_loader_flash_start(&loader_, &flashConfig);
    if (startResult != ESP_LOADER_SUCCESS)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "flash start err=%d", static_cast<int>(startResult));
      setLastError("flash start failed");
      reportStatus("FLASH", errorDetail);
      result = EspProgramResult::FlashStartFailed;
      break;
    }

    reportStatus("FLASH", "flash start ok");
    reportProgress(10);

    uint32_t totalBytesWritten = 0;
    while (true)
    {
      size_t bytesRead = 0;
      memset(payload, 0xFF, sizeof(payload));
      const BenchSdResult readResult = sdCard_.readFile(&file, payload, sizeof(payload), &bytesRead);
      if (readResult != BenchSdResult::Ok)
      {
        char errorDetail[40];
        snprintf(errorDetail, sizeof(errorDetail), "BIN read err=%d", static_cast<int>(readResult));
        setLastError("BIN read failed");
        reportStatus("FILE", errorDetail);
        result = EspProgramResult::FileReadFailed;
        break;
      }

      if (bytesRead == 0)
      {
        reportStatus("VERIFY", "finish + md5");
        const esp_loader_error_t finishResult = esp_loader_flash_finish(&loader_, &flashConfig);
        if (finishResult == ESP_LOADER_SUCCESS)
        {
          reportProgress(100);
          setLastError("flash complete");
          reportStatus("VERIFY", "flash complete");
          result = EspProgramResult::Success;
        }
        else if (finishResult == ESP_LOADER_ERROR_INVALID_MD5)
        {
          char errorDetail[40];
          snprintf(errorDetail, sizeof(errorDetail), "md5 mismatch err=%d", static_cast<int>(finishResult));
          setLastError("flash verify failed");
          reportStatus("VERIFY", errorDetail);
          result = EspProgramResult::FlashVerifyFailed;
        }
        else
        {
          char errorDetail[40];
          snprintf(errorDetail, sizeof(errorDetail), "finish failed err=%d", static_cast<int>(finishResult));
          setLastError("flash finish failed");
          reportStatus("VERIFY", errorDetail);
          result = EspProgramResult::IoError;
        }
        break;
      }

      const esp_loader_error_t writeResult =
          esp_loader_flash_write(&loader_, &flashConfig, payload, static_cast<uint32_t>(bytesRead));
      if (writeResult != ESP_LOADER_SUCCESS)
      {
        char errorDetail[48];
        snprintf(errorDetail,
                 sizeof(errorDetail),
                 "write failed err=%d at %lu",
                 static_cast<int>(writeResult),
                 static_cast<unsigned long>(totalBytesWritten));
        setLastError("flash write failed");
        reportStatus("WRITE", errorDetail);
        result = EspProgramResult::FlashWriteFailed;
        break;
      }

      totalBytesWritten += static_cast<uint32_t>(bytesRead);
      const uint32_t percent = imageSize == 0 ? 10U : 10U + ((totalBytesWritten * 88U) / imageSize);
      reportProgress(static_cast<uint8_t>(percent >= 100U ? 99U : percent));
    }
  } while (false);

  if (fileOpen)
  {
    sdCard_.closeFile(&file);
  }
  esp_loader_deinit(&loader_);
  releaseProgrammerSerial();
  return result;
}

EspProgramResult Esp32Programmer::flashDeflateFromFile(const char *path,
                                                       uint32_t rawSize,
                                                       uint32_t compressedSize,
                                                       const uint8_t expectedMd5Hex[32])
{
  const uint32_t baudCandidates[] = {
      BancSerial::kEspFlashBaud,
      BancSerial::kEspFallbackFlashBaud,
      BancSerial::kEspSafeFlashBaud,
      BancSerial::kEspLastResortFlashBaud,
      BancSerial::kEspBootloaderBaud,
  };

  EspProgramResult lastResult = EspProgramResult::IoError;
  uint32_t lastBaud = 0;

  for (uint8_t i = 0; i < (sizeof(baudCandidates) / sizeof(baudCandidates[0])); ++i)
  {
    const uint32_t baudRate = baudCandidates[i];
    if (baudRate == 0 || baudRate == lastBaud)
    {
      continue;
    }

    char detail[32];
    snprintf(detail, sizeof(detail), "try %lu", static_cast<unsigned long>(baudRate));
    reportStatus("BAUD", detail);

    lastResult = flashDeflateFromFileAtBaud(path, rawSize, compressedSize, expectedMd5Hex, baudRate);
    if (lastResult == EspProgramResult::Success)
    {
      return lastResult;
    }

    if (!shouldRetryAtLowerBaud(lastResult))
    {
      return lastResult;
    }

    lastBaud = baudRate;
    delay(250);
  }

  return lastResult;
}

EspProgramResult Esp32Programmer::flashDeflateFromFileAtBaud(const char *path,
                                                             uint32_t rawSize,
                                                             uint32_t compressedSize,
                                                             const uint8_t expectedMd5Hex[32],
                                                             uint32_t baudRate)
{
  FIL file = {};
  bool fileOpen = false;
  EspProgramResult result = EspProgramResult::IoError;

  do
  {
    loaderPort_.baud_rate = BancSerial::kEspBootloaderBaud;
    reportStatus("ROM", "enter loader");
    reportProgress(2);
    const esp_loader_error_t connectResult = connectLoader();
    if (connectResult == ESP_LOADER_ERROR_TIMEOUT)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "sync timeout err=%d", static_cast<int>(connectResult));
      setLastError("bootloader sync timeout");
      reportStatus(BancOptions::kUseEspFlasherStub ? "STUB" : "ROM", errorDetail);
      result = EspProgramResult::SyncFailed;
      break;
    }
    if (connectResult != ESP_LOADER_SUCCESS)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "connect failed err=%d", static_cast<int>(connectResult));
      setLastError("bootloader connect failed");
      reportStatus(BancOptions::kUseEspFlasherStub ? "STUB" : "ROM", errorDetail);
      result = EspProgramResult::BootloaderEntryFailed;
      break;
    }

    reportStatus(BancOptions::kUseEspFlasherStub ? "STUB" : "ROM", "connected");
    reportProgress(6);

    lastMacValid_ = false;
    if (esp_loader_read_mac(&loader_, lastMac_) == ESP_LOADER_SUCCESS)
    {
      lastMacValid_ = true;
      char deviceIdText[16];
      lastDeviceIdText(deviceIdText, sizeof(deviceIdText));
      reportStatus("MAC", deviceIdText);
    }

    const esp_loader_error_t baudResult = increaseTransmissionRate(baudRate);
    if (baudResult != ESP_LOADER_SUCCESS)
    {
      setLastError("baud change failed");
      result = EspProgramResult::BootloaderEntryFailed;
      break;
    }

    reportStatus("FILE", "open firmware.z");
    const BenchSdResult openResult = sdCard_.openFile(path, &file);
    if (openResult != BenchSdResult::Ok)
    {
      setLastError(openResult == BenchSdResult::CardMissing ? "microSD missing"
                                                            : "failed to open firmware.z");
      reportStatus("FILE", lastErrorText());
      result = openResult == BenchSdResult::CardMissing ? EspProgramResult::SdUnavailable
                                                        : EspProgramResult::FileOpenFailed;
      break;
    }
    fileOpen = true;

    uint8_t header[kDeflateHeaderSize] = {0};
    size_t headerRead = 0;
    const BenchSdResult headerResult = sdCard_.readFile(&file, header, sizeof(header), &headerRead);
    if (headerResult != BenchSdResult::Ok || headerRead != sizeof(header))
    {
      setLastError("firmware.z header read failed");
      reportStatus("FILE", "header read failed");
      result = EspProgramResult::FileReadFailed;
      break;
    }

    static uint8_t payload[16384];
    const uint32_t blockSize = BancOptions::kUseEspFlasherStub ? 16384U : 4096U;
    esp_loader_flash_deflate_cfg_t flashConfig = {
        .offset = 0x00000000U,
        .image_size = alignUp4(rawSize),
        .compressed_size = compressedSize,
        .block_size = blockSize,
    };

    reportStatus("ERASE", "prepare deflate");
    reportProgress(8);
    const esp_loader_error_t startResult = esp_loader_flash_deflate_start(&loader_, &flashConfig);
    if (startResult != ESP_LOADER_SUCCESS)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "deflate start err=%d", static_cast<int>(startResult));
      setLastError("deflate start failed");
      reportStatus("FLASH", errorDetail);
      result = EspProgramResult::FlashStartFailed;
      break;
    }

    reportStatus("FLASH", "deflate start ok");
    reportProgress(10);

    uint32_t compressedWritten = 0;
    while (compressedWritten < compressedSize)
    {
      const uint32_t remaining = compressedSize - compressedWritten;
      const size_t request = remaining < blockSize ? static_cast<size_t>(remaining) : static_cast<size_t>(blockSize);
      size_t bytesRead = 0;
      const BenchSdResult readResult = sdCard_.readFile(&file, payload, request, &bytesRead);
      if (readResult != BenchSdResult::Ok || bytesRead == 0)
      {
        char errorDetail[40];
        snprintf(errorDetail, sizeof(errorDetail), "Z read err=%d", static_cast<int>(readResult));
        setLastError("firmware.z read failed");
        reportStatus("FILE", errorDetail);
        result = EspProgramResult::FileReadFailed;
        break;
      }

      const esp_loader_error_t writeResult =
          esp_loader_flash_deflate_write(&loader_, &flashConfig, payload, static_cast<uint32_t>(bytesRead));
      if (writeResult != ESP_LOADER_SUCCESS)
      {
        char errorDetail[56];
        snprintf(errorDetail,
                 sizeof(errorDetail),
                 "deflate write err=%d at %lu",
                 static_cast<int>(writeResult),
                 static_cast<unsigned long>(compressedWritten));
        setLastError("deflate write failed");
        reportStatus("WRITE", errorDetail);
        result = EspProgramResult::FlashWriteFailed;
        break;
      }

      compressedWritten += static_cast<uint32_t>(bytesRead);
      const uint32_t percent = 10U + ((compressedWritten * 84U) / compressedSize);
      reportProgress(static_cast<uint8_t>(percent >= 98U ? 98U : percent));
    }

    if (result != EspProgramResult::IoError)
    {
      break;
    }

    reportStatus("VERIFY", "finish deflate");
    esp_loader_error_t finishResult = esp_loader_flash_deflate_finish(&loader_, &flashConfig);
    if (finishResult != ESP_LOADER_SUCCESS)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "deflate end err=%d", static_cast<int>(finishResult));
      setLastError("deflate finish failed");
      reportStatus("VERIFY", errorDetail);
      result = EspProgramResult::IoError;
      break;
    }

    reportStatus("VERIFY", "md5 known");
    finishResult = esp_loader_flash_verify_known_md5(&loader_, 0x00000000U, alignUp4(rawSize), expectedMd5Hex);
    if (finishResult == ESP_LOADER_SUCCESS)
    {
      reportProgress(100);
      setLastError("flash complete");
      reportStatus("VERIFY", "flash complete");
      result = EspProgramResult::Success;
    }
    else if (finishResult == ESP_LOADER_ERROR_INVALID_MD5)
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "md5 mismatch err=%d", static_cast<int>(finishResult));
      setLastError("flash verify failed");
      reportStatus("VERIFY", errorDetail);
      result = EspProgramResult::FlashVerifyFailed;
    }
    else
    {
      char errorDetail[40];
      snprintf(errorDetail, sizeof(errorDetail), "md5 err=%d", static_cast<int>(finishResult));
      setLastError("flash verify failed");
      reportStatus("VERIFY", errorDetail);
      result = EspProgramResult::IoError;
    }
  } while (false);

  if (fileOpen)
  {
    sdCard_.closeFile(&file);
  }
  esp_loader_deinit(&loader_);
  releaseProgrammerSerial();
  return result;
}

bool Esp32Programmer::shouldRetryAtLowerBaud(EspProgramResult result) const
{
  switch (result)
  {
  case EspProgramResult::BootloaderEntryFailed:
  case EspProgramResult::SyncFailed:
  case EspProgramResult::FlashStartFailed:
  case EspProgramResult::FlashWriteFailed:
  case EspProgramResult::FlashVerifyFailed:
  case EspProgramResult::IoError:
    return true;
  case EspProgramResult::Success:
  case EspProgramResult::SdUnavailable:
  case EspProgramResult::FirmwareMissing:
  case EspProgramResult::FileOpenFailed:
  case EspProgramResult::FileReadFailed:
  case EspProgramResult::StubNotIntegrated:
  case EspProgramResult::InvalidFirmwareImage:
  default:
    return false;
  }
}

uint32_t Esp32Programmer::alignUp4(uint32_t value)
{
  return (value + 3U) & ~0x03U;
}

uint32_t Esp32Programmer::readLe32(const uint8_t *data)
{
  return static_cast<uint32_t>(data[0]) |
         (static_cast<uint32_t>(data[1]) << 8) |
         (static_cast<uint32_t>(data[2]) << 16) |
         (static_cast<uint32_t>(data[3]) << 24);
}

bool Esp32Programmer::isHexMd5(const uint8_t md5Hex[32])
{
  for (uint8_t i = 0; i < 32; ++i)
  {
    const uint8_t value = md5Hex[i];
    const bool isDigit = value >= '0' && value <= '9';
    const bool isLowerHex = value >= 'a' && value <= 'f';
    const bool isUpperHex = value >= 'A' && value <= 'F';
    if (!isDigit && !isLowerHex && !isUpperHex)
    {
      return false;
    }
  }

  return true;
}

void Esp32Programmer::reportProgress(uint8_t percent)
{
  lastProgressPercent_ = percent;
  if (progressCallback_ != nullptr)
  {
    progressCallback_(percent, progressContext_);
  }
}

void Esp32Programmer::reportStatus(const char *stage, const char *detail)
{
  if (statusCallback_ != nullptr)
  {
    statusCallback_(stage, detail, statusContext_);
  }
}

void Esp32Programmer::setLastError(const char *text)
{
  lastErrorText_ = text ? text : "";
}

bool Esp32Programmer::lastDeviceIdText(char *out, size_t outLen) const
{
  if (out == nullptr || outLen == 0)
  {
    return false;
  }
  out[0] = 0;
  if (!lastMacValid_)
  {
    return false;
  }
  // Reproduit DeviceIdentity du firmware tapis : id = mac[5] mac[4] 00
  // mac[2] mac[1] mac[0] (l octet 3 est perdu, remplace par un 00 litteral).
  snprintf(out,
           outLen,
           "%02X%02X00%02X%02X%02X",
           lastMac_[5],
           lastMac_[4],
           lastMac_[2],
           lastMac_[1],
           lastMac_[0]);
  return true;
}

const char *Esp32Programmer::lastErrorText() const
{
  return lastErrorText_.c_str();
}

const char *Esp32Programmer::resultToString(EspProgramResult result)
{
  switch (result)
  {
  case EspProgramResult::Success:
    return "Success";
  case EspProgramResult::SyncFailed:
    return "SyncFailed";
  case EspProgramResult::BootloaderEntryFailed:
    return "BootloaderEntryFailed";
  case EspProgramResult::SdUnavailable:
    return "SdUnavailable";
  case EspProgramResult::FirmwareMissing:
    return "FirmwareMissing";
  case EspProgramResult::FileOpenFailed:
    return "FileOpenFailed";
  case EspProgramResult::FileReadFailed:
    return "FileReadFailed";
  case EspProgramResult::StubNotIntegrated:
    return "StubNotIntegrated";
  case EspProgramResult::FlashStartFailed:
    return "FlashStartFailed";
  case EspProgramResult::FlashWriteFailed:
    return "FlashWriteFailed";
  case EspProgramResult::FlashVerifyFailed:
    return "FlashVerifyFailed";
  case EspProgramResult::InvalidFirmwareImage:
    return "InvalidFirmwareImage";
  case EspProgramResult::IoError:
  default:
    return "IoError";
  }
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
