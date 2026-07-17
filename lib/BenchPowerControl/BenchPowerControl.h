/**
  ******************************************************************************
  * @file    BenchPowerControl.h
  * @brief   Bench 42 V nominal power enable control interface.
  ******************************************************************************
  */

#ifndef BENCH_POWER_CONTROL_H
#define BENCH_POWER_CONTROL_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  Controls the bench-side 42 V nominal enable output.
  *
  * The class tracks the logical requested state and applies the configured
  * hardware polarity from BancLevels. It does not implement a soft-start by
  * itself; the ramp is provided by the external high-side gate network.
  */
class BenchPowerControl
{
public:
  /**
    * @brief  Configure GPIOs and force the power path to the disabled state.
    */
  void begin();

  /**
    * @brief  Drive POWER_42V_EN according to the polarity defined in config.
    * @param  enabled Requested logical power state.
    */
  void setTestPowerEnabled(bool enabled);

  /**
    * @brief  Return the last logical command sent by this class.
    * @retval true  Test power was requested ON.
    * @retval false Test power was requested OFF.
    */
  bool isTestPowerEnabled() const;

  /**
    * @brief  Report power-good state for the 42 V nominal test path.
    * @note   When no dedicated input exists, this mirrors the requested state.
    *         Rail validation is performed separately by BenchMeasurements.
    */
  bool isPowerGood() const;

private:
  /* Private variables -------------------------------------------------------*/
  bool enabled_ = false;
};

#endif
