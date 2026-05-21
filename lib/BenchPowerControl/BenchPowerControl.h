#ifndef BENCH_POWER_CONTROL_H
#define BENCH_POWER_CONTROL_H

#include <Arduino.h>

class BenchPowerControl
{
public:
  void begin();
  void setTestPowerEnabled(bool enabled);
  bool isTestPowerEnabled() const;
  bool isPowerGood() const;

private:
  bool enabled_ = false;
};

#endif

