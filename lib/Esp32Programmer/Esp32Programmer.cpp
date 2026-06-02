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

bool Esp32Programmer::enterBootloader()
{
  ensureProgrammerSerialReady();

  // ESP32-C3 enters ROM serial bootloader when GPIO9 is held low at reset.
  setBootAsserted(true);
  delay(10);

  setResetAsserted(true);
  delay(BancTimeouts::kBootloaderResetLowMs);

  setResetAsserted(false);
  delay(BancTimeouts::kBootloaderPostResetMs);

  drainInput(40);
  releaseProgrammerSerial();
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
  reportProgress(0);
  setLastError("");

  if (!BancOptions::kEnableSdCard)
  {
    setLastError("SD disabled");
    return EspProgramResult::SdUnavailable;
  }

  uint32_t imageSize = 0;
  const BenchSdResult sdResult = sdCard_.statFile(path, &imageSize);
  if (sdResult == BenchSdResult::CardMissing)
  {
    setLastError("microSD missing");
    return EspProgramResult::SdUnavailable;
  }

  if (sdResult != BenchSdResult::Ok)
  {
    setLastError("firmware BIN missing");
    return EspProgramResult::FirmwareMissing;
  }

  if (imageSize == 0)
  {
    setLastError("firmware BIN empty");
    return EspProgramResult::FirmwareMissing;
  }

  if (!BancOptions::kEnableEspSerialFlasher)
  {
    setLastError("serial flasher disabled");
    return EspProgramResult::StubNotIntegrated;
  }

  return flashFromFile(path, imageSize);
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
  esp_loader_connect_args_t connectArgs = ESP_LOADER_CONNECT_DEFAULT();
  RETURN_ON_ERROR(esp_loader_init_uart(&loader_, &loaderPort_.port));
  return esp_loader_connect(&loader_, &connectArgs);
}

EspProgramResult Esp32Programmer::flashFromFile(const char *path, uint32_t imageSize)
{
  FIL file = {};
  const BenchSdResult openResult = sdCard_.openFile(path, &file);
  if (openResult != BenchSdResult::Ok)
  {
    setLastError(openResult == BenchSdResult::CardMissing ? "microSD missing"
                                                          : "failed to open BIN");
    return openResult == BenchSdResult::CardMissing ? EspProgramResult::SdUnavailable
                                                    : EspProgramResult::FileOpenFailed;
  }

  EspProgramResult result = EspProgramResult::IoError;
  ensureProgrammerSerialReady();

  do
  {
    const esp_loader_error_t connectResult = connectLoader();
    if (connectResult == ESP_LOADER_ERROR_TIMEOUT)
    {
      setLastError("bootloader sync timeout");
      result = EspProgramResult::SyncFailed;
      break;
    }
    if (connectResult != ESP_LOADER_SUCCESS)
    {
      setLastError("bootloader connect failed");
      result = EspProgramResult::BootloaderEntryFailed;
      break;
    }

    constexpr uint32_t kFlashOffset = 0x00000000U;
    constexpr uint32_t kFlashBlockSize = 1024U;
    uint8_t payload[kFlashBlockSize] = {0};

    esp_loader_flash_cfg_t flashConfig = {
        .offset = kFlashOffset,
        .image_size = alignUp4(imageSize),
        .block_size = kFlashBlockSize,
        .skip_verify = false,
    };

    const esp_loader_error_t startResult = esp_loader_flash_start(&loader_, &flashConfig);
    if (startResult != ESP_LOADER_SUCCESS)
    {
      setLastError("flash start failed");
      result = EspProgramResult::FlashStartFailed;
      break;
    }

    uint32_t totalBytesWritten = 0;
    while (true)
    {
      size_t bytesRead = 0;
      memset(payload, 0xFF, sizeof(payload));
      const BenchSdResult readResult = sdCard_.readFile(&file, payload, sizeof(payload), &bytesRead);
      if (readResult != BenchSdResult::Ok)
      {
        setLastError("BIN read failed");
        result = EspProgramResult::FileReadFailed;
        break;
      }

      if (bytesRead == 0)
      {
        const esp_loader_error_t finishResult = esp_loader_flash_finish(&loader_, &flashConfig);
        if (finishResult == ESP_LOADER_SUCCESS)
        {
          reportProgress(100);
          setLastError("flash complete");
          result = EspProgramResult::Success;
        }
        else if (finishResult == ESP_LOADER_ERROR_INVALID_MD5)
        {
          setLastError("flash verify failed");
          result = EspProgramResult::FlashVerifyFailed;
        }
        else
        {
          setLastError("flash finish failed");
          result = EspProgramResult::IoError;
        }
        break;
      }

      const esp_loader_error_t writeResult =
          esp_loader_flash_write(&loader_, &flashConfig, payload, static_cast<uint32_t>(bytesRead));
      if (writeResult != ESP_LOADER_SUCCESS)
      {
        setLastError("flash write failed");
        result = EspProgramResult::FlashWriteFailed;
        break;
      }

      totalBytesWritten += static_cast<uint32_t>(bytesRead);
      const uint32_t percent = imageSize == 0 ? 0U : (totalBytesWritten * 100U) / imageSize;
      reportProgress(static_cast<uint8_t>(percent >= 100U ? 99U : percent));
    }
  } while (false);

  sdCard_.closeFile(&file);
  esp_loader_deinit(&loader_);
  releaseProgrammerSerial();
  return result;
}

uint32_t Esp32Programmer::alignUp4(uint32_t value)
{
  return (value + 3U) & ~0x03U;
}

void Esp32Programmer::reportProgress(uint8_t percent)
{
  lastProgressPercent_ = percent;
  if (progressCallback_ != nullptr)
  {
    progressCallback_(percent, progressContext_);
  }
}

void Esp32Programmer::setLastError(const char *text)
{
  lastErrorText_ = text ? text : "";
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
