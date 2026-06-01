#include "BenchPowerControl.h"

#include "BancConfig.h"

void BenchPowerControl::begin()
{
  pinMode(BancPins::kPower42VEnable, OUTPUT);
  if (BancPins::kPower42VGood >= 0)
  {
    pinMode(BancPins::kPower42VGood, INPUT_PULLUP);
  }
  setTestPowerEnabled(false);
}

void BenchPowerControl::setTestPowerEnabled(bool enabled)
{
  enabled_ = enabled;
  digitalWrite(BancPins::kPower42VEnable,
               enabled ? BancLevels::kPower42VEnableActiveLevel
                       : !BancLevels::kPower42VEnableActiveLevel);
}

bool BenchPowerControl::isTestPowerEnabled() const
{
  return enabled_;
}

bool BenchPowerControl::isPowerGood() const
{
  if (BancOptions::kEnableSimulation)
  {
    return enabled_;
  }

  if (BancPins::kPower42VGood < 0)
  {
    return enabled_;
  }

  return digitalRead(BancPins::kPower42VGood) == HIGH;
}
