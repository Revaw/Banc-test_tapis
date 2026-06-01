#ifndef BENCH_SD_CARD_H
#define BENCH_SD_CARD_H

#include <Arduino.h>

#include <ff.h>

enum class BenchSdResult : uint8_t
{
  Ok,
  CardMissing,
  DriverLinkFailed,
  MountFailed,
  PathTooLong,
  OpenFailed,
  ReadFailed,
  StatFailed,
  InvalidParameter
};

class BenchSdCard
{
public:
  void begin();
  bool hasCardDetectSignal() const;
  bool isCardInserted() const;
  bool isMounted() const;
  BenchSdResult ensureMounted();
  BenchSdResult statFile(const char *path, uint32_t *sizeBytes);
  BenchSdResult openFile(const char *path, FIL *file);
  BenchSdResult readFile(FIL *file, void *buffer, size_t capacity, size_t *bytesRead);
  void closeFile(FIL *file);
  const char *lastErrorText() const;

private:
  BenchSdResult linkDriverIfNeeded();
  BenchSdResult buildFatFsPath(const char *path, char *dest, size_t destCapacity) const;
  void setLastError(const char *text);

  FATFS fatfs_ = {};
  char logicalDrivePath_[4] = {};
  String lastErrorText_;
  bool driverLinked_ = false;
  bool mounted_ = false;
};

#endif
