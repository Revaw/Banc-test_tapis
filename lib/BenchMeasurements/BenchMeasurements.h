#ifndef BENCH_MEASUREMENTS_H
#define BENCH_MEASUREMENTS_H

#include <Arduino.h>

#include "BenchTypes.h"

class BenchMeasurements
{
public:
  void begin();
  BenchMeasurementsSnapshot readSnapshot() const;
  bool isCardPresent() const;
  float readRail12V() const;
  float readRail3V3() const;
  float readHeaterCurrentMa() const;

private:
  float readVoltageFromAdcPin(int pin, float scale) const;
};

#endif

