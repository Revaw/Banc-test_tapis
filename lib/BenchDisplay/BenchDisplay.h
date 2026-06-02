#ifndef BENCH_DISPLAY_H
#define BENCH_DISPLAY_H

#include <Arduino.h>

#include "BenchBmsSimulator.h"
#include "BenchTypes.h"

class BenchDisplay
{
public:
  void begin();
  void setStatus(const char *stateText, const char *detailText);
  void setMeasurements(const BenchMeasurementsSnapshot &snapshot);
  void setBmsActivity(const BenchBmsActivity &activity);
  void setFlashProgress(uint8_t percent);
  void setSerialMirrorEnabled(bool enabled);
  void update();

private:
  void render();

  String stateText_;
  String detailText_;
  BenchMeasurementsSnapshot measurements_ = {};
  BenchBmsActivity bmsActivity_ = {};
  uint8_t flashProgressPercent_ = 0;
  bool serialMirrorEnabled_ = true;
  bool dirty_ = false;
  unsigned long lastRenderMs_ = 0;
};

#endif
