/**
  ******************************************************************************
  * @file    BenchSdCard.h
  * @brief   FatFs wrapper for the WeAct onboard SDMMC1 microSD slot.
  ******************************************************************************
  */

#ifndef BENCH_SD_CARD_H
#define BENCH_SD_CARD_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>

#include <ff.h>

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  Result codes returned by the bench SD wrapper.
  */
enum class BenchSdResult : uint8_t
{
  Ok,
  CardMissing,
  DriverLinkFailed,
  MountFailed,
  PathTooLong,
  OpenFailed,
  ReadFailed,
  WriteFailed,
  StatFailed,
  InvalidParameter
};

/**
  * @brief  FatFs wrapper for the WeAct onboard microSD wired through SDMMC1.
  *
  * Paths passed to this class use application-style absolute paths such as
  * "/firmware.bin"; the wrapper prepends the FatFs logical drive internally.
  */
class BenchSdCard
{
public:
  /**
    * @brief  Prepare the SD wrapper. Mounting is lazy on first file access.
    */
  void begin();

  /**
    * @brief  Report whether the design uses a card-detect input.
    */
  bool hasCardDetectSignal() const;

  /**
    * @brief  Check card presence when card-detect is enabled.
    * @note   When no detect input is configured, this returns true.
    */
  bool isCardInserted() const;

  /**
    * @brief  Return true after the most recent successful mount.
    */
  bool isMounted() const;

  /**
    * @brief  Link the FatFs driver and mount the volume if needed.
    */
  BenchSdResult ensureMounted();

  /**
    * @brief  Read file metadata and return its size.
    * @param  path Application path, for example "/firmware.bin".
    * @param  sizeBytes Destination for the file size.
    */
  BenchSdResult statFile(const char *path, uint32_t *sizeBytes);

  /**
    * @brief  Open a file for sequential reads.
    */
  BenchSdResult openFile(const char *path, FIL *file);

  /**
    * @brief  Read the next chunk from an already opened file.
    */
  BenchSdResult readFile(FIL *file, void *buffer, size_t capacity, size_t *bytesRead);

  /**
    * @brief  Append one CRLF-terminated line, creating the log file if needed.
    */
  BenchSdResult appendLine(const char *path, const char *line);

  /**
    * @brief  Close an opened FatFs handle.
    */
  void closeFile(FIL *file);

  /**
    * @brief  Return human-readable detail for the last operation.
    */
  const char *lastErrorText() const;

private:
  /* Private functions -------------------------------------------------------*/
  BenchSdResult linkDriverIfNeeded();
  BenchSdResult buildFatFsPath(const char *path, char *dest, size_t destCapacity) const;
  void setLastError(const char *text);

  /* Private variables -------------------------------------------------------*/
  FATFS fatfs_ = {};
  char logicalDrivePath_[4] = {};
  String lastErrorText_;
  bool driverLinked_ = false;
  bool mounted_ = false;
};

#endif
