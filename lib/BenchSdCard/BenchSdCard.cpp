#include "BenchSdCard.h"

#include "BancConfig.h"

#include <FatFs.h>
#include <ff_gen_drv.h>
#include <pinmap.h>

namespace
{
constexpr uint8_t kMsdOk = 0U;
constexpr uint8_t kMsdError = 1U;
constexpr uint32_t kSdClockDiv = 118U;

using BspSdCardInfo = HAL_SD_CardInfoTypeDef;

SD_HandleTypeDef gSdHandle = {};
bool gSdInitialized = false;

void configureSdPins()
{
  pin_function(BancPins::kSdCmd, STM_PIN_DATA(STM_MODE_AF_PP, GPIO_NOPULL, GPIO_AF12_SDIO1));
  pin_function(BancPins::kSdCk, STM_PIN_DATA(STM_MODE_AF_PP, GPIO_NOPULL, GPIO_AF12_SDIO1));
  pin_function(BancPins::kSdD0, STM_PIN_DATA(STM_MODE_AF_PP, GPIO_PULLUP, GPIO_AF12_SDIO1));
  pin_function(BancPins::kSdD1, STM_PIN_DATA(STM_MODE_AF_PP, GPIO_PULLUP, GPIO_AF12_SDIO1));
  pin_function(BancPins::kSdD2, STM_PIN_DATA(STM_MODE_AF_PP, GPIO_PULLUP, GPIO_AF12_SDIO1));
  pin_function(BancPins::kSdD3, STM_PIN_DATA(STM_MODE_AF_PP, GPIO_PULLUP, GPIO_AF12_SDIO1));
}
} // namespace

extern "C"
{
uint8_t BSP_SD_Init(void)
{
  if (BancLevels::kUseSdDetectSignal &&
      BancPins::kSdDetect >= 0 &&
      digitalRead(BancPins::kSdDetect) != BancLevels::kSdDetectPresentLevel)
  {
    gSdInitialized = false;
    return kMsdError;
  }

  if (gSdInitialized)
  {
    return kMsdOk;
  }

  memset(&gSdHandle, 0, sizeof(gSdHandle));
  gSdHandle.Instance = SDMMC1;
  gSdHandle.Init.ClockEdge = SDMMC_CLOCK_EDGE_RISING;
  gSdHandle.Init.ClockPowerSave = SDMMC_CLOCK_POWER_SAVE_DISABLE;
  gSdHandle.Init.BusWide = SDMMC_BUS_WIDE_1B;
  gSdHandle.Init.HardwareFlowControl = SDMMC_HARDWARE_FLOW_CONTROL_DISABLE;
  gSdHandle.Init.ClockDiv = kSdClockDiv;

  if (HAL_SD_Init(&gSdHandle) != HAL_OK)
  {
    gSdInitialized = false;
    return kMsdError;
  }

  if (HAL_SD_ConfigWideBusOperation(&gSdHandle, SDMMC_BUS_WIDE_4B) != HAL_OK)
  {
    HAL_SD_DeInit(&gSdHandle);
    gSdInitialized = false;
    return kMsdError;
  }

  gSdInitialized = true;
  return kMsdOk;
}

uint8_t BSP_SD_ReadBlocks(uint32_t *pData, uint32_t ReadAddr, uint32_t NumOfBlocks, uint32_t Timeout)
{
  if (HAL_SD_ReadBlocks(&gSdHandle,
                        reinterpret_cast<uint8_t *>(pData),
                        ReadAddr,
                        NumOfBlocks,
                        Timeout) != HAL_OK)
  {
    return kMsdError;
  }

  return kMsdOk;
}

uint8_t BSP_SD_WriteBlocks(uint32_t *pData, uint32_t WriteAddr, uint32_t NumOfBlocks, uint32_t Timeout)
{
  if (HAL_SD_WriteBlocks(&gSdHandle,
                         reinterpret_cast<uint8_t *>(pData),
                         WriteAddr,
                         NumOfBlocks,
                         Timeout) != HAL_OK)
  {
    return kMsdError;
  }

  return kMsdOk;
}

uint8_t BSP_SD_GetCardState(void)
{
  return HAL_SD_GetCardState(&gSdHandle) == HAL_SD_CARD_TRANSFER ? kMsdOk : kMsdError;
}

uint8_t BSP_SD_GetStatus(void)
{
  return BSP_SD_GetCardState();
}

void BSP_SD_GetCardInfo(BspSdCardInfo *cardInfo)
{
  if (cardInfo == nullptr)
  {
    return;
  }

  HAL_SD_GetCardInfo(&gSdHandle, cardInfo);
}

void HAL_SD_MspInit(SD_HandleTypeDef *hsd)
{
  if (hsd == nullptr || hsd->Instance != SDMMC1)
  {
    return;
  }

  __HAL_RCC_SDMMC1_CLK_ENABLE();
  configureSdPins();
}

void HAL_SD_MspDeInit(SD_HandleTypeDef *hsd)
{
  if (hsd == nullptr || hsd->Instance != SDMMC1)
  {
    return;
  }

  __HAL_RCC_SDMMC1_CLK_DISABLE();
}
}

void BenchSdCard::begin()
{
  if (hasCardDetectSignal())
  {
    pinMode(BancPins::kSdDetect, INPUT_PULLUP);
  }

  mounted_ = false;
  setLastError("SD idle");
}

bool BenchSdCard::hasCardDetectSignal() const
{
  return BancLevels::kUseSdDetectSignal && BancPins::kSdDetect >= 0;
}

bool BenchSdCard::isCardInserted() const
{
  if (!hasCardDetectSignal())
  {
    return true;
  }

  return digitalRead(BancPins::kSdDetect) == BancLevels::kSdDetectPresentLevel;
}

bool BenchSdCard::isMounted() const
{
  return mounted_;
}

BenchSdResult BenchSdCard::ensureMounted()
{
  if (hasCardDetectSignal() && !isCardInserted())
  {
    mounted_ = false;
    setLastError("microSD absente");
    return BenchSdResult::CardMissing;
  }

  if (mounted_)
  {
    return BenchSdResult::Ok;
  }

  const BenchSdResult linkResult = linkDriverIfNeeded();
  if (linkResult != BenchSdResult::Ok)
  {
    mounted_ = false;
    return linkResult;
  }

  const FRESULT mountResult = f_mount(&fatfs_, logicalDrivePath_, 1);
  if (mountResult != FR_OK)
  {
    mounted_ = false;
    setLastError("Montage FAT echoue");
    return BenchSdResult::MountFailed;
  }

  mounted_ = true;
  setLastError("SD montee");
  return BenchSdResult::Ok;
}

BenchSdResult BenchSdCard::statFile(const char *path, uint32_t *sizeBytes)
{
  if (sizeBytes == nullptr)
  {
    setLastError("Parametre taille nul");
    return BenchSdResult::InvalidParameter;
  }

  const BenchSdResult mountResult = ensureMounted();
  if (mountResult != BenchSdResult::Ok)
  {
    return mountResult;
  }

  char fullPath[128];
  const BenchSdResult pathResult = buildFatFsPath(path, fullPath, sizeof(fullPath));
  if (pathResult != BenchSdResult::Ok)
  {
    return pathResult;
  }

  FILINFO fileInfo = {};
  const FRESULT statResult = f_stat(fullPath, &fileInfo);
  if (statResult != FR_OK)
  {
    setLastError("BIN introuvable");
    return BenchSdResult::StatFailed;
  }

  *sizeBytes = fileInfo.fsize;
  setLastError("BIN detecte");
  return BenchSdResult::Ok;
}

BenchSdResult BenchSdCard::openFile(const char *path, FIL *file)
{
  if (file == nullptr)
  {
    setLastError("Handle fichier nul");
    return BenchSdResult::InvalidParameter;
  }

  const BenchSdResult mountResult = ensureMounted();
  if (mountResult != BenchSdResult::Ok)
  {
    return mountResult;
  }

  char fullPath[128];
  const BenchSdResult pathResult = buildFatFsPath(path, fullPath, sizeof(fullPath));
  if (pathResult != BenchSdResult::Ok)
  {
    return pathResult;
  }

  memset(file, 0, sizeof(FIL));
  const FRESULT openResult = f_open(file, fullPath, FA_READ | FA_OPEN_EXISTING);
  if (openResult != FR_OK)
  {
    setLastError("Ouverture BIN echouee");
    return BenchSdResult::OpenFailed;
  }

  setLastError("BIN ouvert");
  return BenchSdResult::Ok;
}

BenchSdResult BenchSdCard::readFile(FIL *file, void *buffer, size_t capacity, size_t *bytesRead)
{
  if (file == nullptr || buffer == nullptr || bytesRead == nullptr)
  {
    setLastError("Lecture SD invalide");
    return BenchSdResult::InvalidParameter;
  }

  UINT localRead = 0;
  const FRESULT readResult = f_read(file, buffer, static_cast<UINT>(capacity), &localRead);
  if (readResult != FR_OK)
  {
    *bytesRead = 0;
    setLastError("Lecture BIN echouee");
    return BenchSdResult::ReadFailed;
  }

  *bytesRead = localRead;
  setLastError("Lecture BIN OK");
  return BenchSdResult::Ok;
}

BenchSdResult BenchSdCard::appendLine(const char *path, const char *line)
{
  if (path == nullptr || line == nullptr)
  {
    setLastError("Ecriture SD invalide");
    return BenchSdResult::InvalidParameter;
  }

  const BenchSdResult mountResult = ensureMounted();
  if (mountResult != BenchSdResult::Ok)
  {
    return mountResult;
  }

  char fullPath[128];
  const BenchSdResult pathResult = buildFatFsPath(path, fullPath, sizeof(fullPath));
  if (pathResult != BenchSdResult::Ok)
  {
    setLastError("Chemin log invalide");
    return pathResult;
  }

  FIL file = {};
  const FRESULT openResult = f_open(&file, fullPath, FA_OPEN_APPEND | FA_WRITE | FA_OPEN_ALWAYS);
  if (openResult != FR_OK)
  {
    setLastError("Ouverture log echouee");
    return BenchSdResult::OpenFailed;
  }

  UINT bytesWritten = 0;
  const UINT lineLength = static_cast<UINT>(strlen(line));
  FRESULT writeResult = f_write(&file, line, lineLength, &bytesWritten);
  if (writeResult == FR_OK)
  {
    const char newline[] = "\r\n";
    UINT newlineWritten = 0;
    writeResult = f_write(&file, newline, sizeof(newline) - 1U, &newlineWritten);
    if (writeResult == FR_OK)
    {
      f_sync(&file);
    }
  }
  f_close(&file);

  if (writeResult != FR_OK || bytesWritten != lineLength)
  {
    setLastError("Ecriture log echouee");
    return BenchSdResult::WriteFailed;
  }

  setLastError("Log SD ecrit");
  return BenchSdResult::Ok;
}

void BenchSdCard::closeFile(FIL *file)
{
  if (file == nullptr)
  {
    return;
  }

  f_close(file);
}

const char *BenchSdCard::lastErrorText() const
{
  return lastErrorText_.c_str();
}

BenchSdResult BenchSdCard::linkDriverIfNeeded()
{
  if (driverLinked_)
  {
    return BenchSdResult::Ok;
  }

  memset(logicalDrivePath_, 0, sizeof(logicalDrivePath_));
  if (FATFS_LinkDriver(&SD_Driver, logicalDrivePath_) != 0)
  {
    setLastError("Lien driver SD echoue");
    return BenchSdResult::DriverLinkFailed;
  }

  driverLinked_ = true;
  setLastError("Driver SD lie");
  return BenchSdResult::Ok;
}

BenchSdResult BenchSdCard::buildFatFsPath(const char *path, char *dest, size_t destCapacity) const
{
  if (path == nullptr || dest == nullptr || destCapacity == 0)
  {
    return BenchSdResult::InvalidParameter;
  }

  const char *relativePath = path[0] == '/' ? path + 1 : path;
  const int written = snprintf(dest, destCapacity, "%s%s", logicalDrivePath_, relativePath);
  if (written <= 0 || static_cast<size_t>(written) >= destCapacity)
  {
    return BenchSdResult::PathTooLong;
  }

  return BenchSdResult::Ok;
}

void BenchSdCard::setLastError(const char *text)
{
  lastErrorText_ = text ? text : "";
}
