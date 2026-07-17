/**
  ******************************************************************************
  * @file    BenchMeasurements.h
  * @brief   Bench analog rail and board-presence measurement interface.
  ******************************************************************************
  */

#ifndef BENCH_MEASUREMENTS_H
#define BENCH_MEASUREMENTS_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>

#include "BenchTypes.h"

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  Reads bench analog channels and tapis board presence.
  *
  * Voltage values are returned in engineering units after applying the divider
  * coefficients from BancCalibration. Raw ADC counts are also exposed so SD
  * logs can validate calibration and diagnose hardware faults.
  */
class BenchMeasurements
{
public:
  /**
    * @brief  Configure presence and ADC pins.
    */
  void begin();

  /**
    * @brief  Capture all measured channels in one structure.
    * @retval BenchMeasurementsSnapshot Reconstructed values and raw ADC counts.
    */
  BenchMeasurementsSnapshot readSnapshot() const;

  /**
    * @brief  Return tapis board presence state.
    */
  bool isCardPresent() const;

  /**
    * @brief  Read reconstructed 12 V rail voltage.
    */
  float readRail12V() const;

  /**
    * @brief  Read reconstructed 3.3 V rail voltage.
    */
  float readRail3V3() const;

  /**
    * @brief  Read estimated heater current in mA.
    */
  float readHeaterCurrentMa() const;

  /**
    * @brief  Read raw ADC count for the 12 V measurement channel.
    */
  uint16_t readRail12VRaw() const;

  /**
    * @brief  Read raw ADC count for the 3.3 V measurement channel.
    */
  uint16_t readRail3V3Raw() const;

  /**
    * @brief  Read raw ADC count for the heater current measurement channel.
    */
  uint16_t readHeaterCurrentRaw() const;

private:
  /* Private functions -------------------------------------------------------*/
  uint16_t readRawAdcPin(int pin) const;
  float readVoltageFromAdcPin(int pin, float scale) const;
};

#endif
