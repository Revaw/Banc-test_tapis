/**
  ******************************************************************************
  * @file    BenchTypes.h
  * @brief   Common bench state, error and measurement types.
  ******************************************************************************
  */

#ifndef BENCH_TYPES_H
#define BENCH_TYPES_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  High-level states used by the original full bench state-machine.
  * @note   The active auto firmware in src/main.cpp has its own smaller enum.
  */
enum class BenchState : uint8_t
{
  Ready,
  CardDetect,
  PowerOn,
  ValidateRails,
  FlashEsp,
  BootFirmware,
  TestBms485,
  TestExt485,
  TestHeater,
  Pass,
  Fail
};

/**
  * @brief  Stable error identifiers shown on display and in logs.
  */
enum class BenchError : uint8_t
{
  None,
  E_CARD,
  E_PWR_RAMP,
  E_12V,
  E_3V3,
  E_FLASH,
  E_BOOT,
  E_BMS485,
  E_EXT485,
  E_HEATER_OFF,
  E_HEATER_ON,
  E_SD
};

/**
  * @brief  One coherent measurement sample.
  *
  * It carries both reconstructed values and raw ADC counts so a failed test can
  * be debugged after the SD card is removed.
  */
struct BenchMeasurementsSnapshot
{
  bool cardPresent = false;
  float rail12V = 0.0f;
  float rail3V3 = 0.0f;
  float heaterCurrentMa = 0.0f;
  uint16_t raw12VAdc = 0;
  uint16_t raw3V3Adc = 0;
  uint16_t rawHeaterAdc = 0;
};

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  Convert a BenchState value to display/log text.
  */
inline const char *benchStateToString(BenchState state)
{
  switch (state)
  {
  case BenchState::Ready:
    return "READY";
  case BenchState::CardDetect:
    return "CARD?";
  case BenchState::PowerOn:
    return "POWER";
  case BenchState::ValidateRails:
    return "RAILS";
  case BenchState::FlashEsp:
    return "FLASH";
  case BenchState::BootFirmware:
    return "BOOT";
  case BenchState::TestBms485:
    return "BMS";
  case BenchState::TestExt485:
    return "EXT485";
  case BenchState::TestHeater:
    return "HEATER";
  case BenchState::Pass:
    return "PASS";
  case BenchState::Fail:
    return "FAIL";
  default:
    return "UNKNOWN";
  }
}

/**
  * @brief  Convert a BenchError value to display/log text.
  */
inline const char *benchErrorToString(BenchError error)
{
  switch (error)
  {
  case BenchError::None:
    return "NONE";
  case BenchError::E_CARD:
    return "E_CARD";
  case BenchError::E_PWR_RAMP:
    return "E_PWR_RAMP";
  case BenchError::E_12V:
    return "E_12V";
  case BenchError::E_3V3:
    return "E_3V3";
  case BenchError::E_FLASH:
    return "E_FLASH";
  case BenchError::E_BOOT:
    return "E_BOOT";
  case BenchError::E_BMS485:
    return "E_BMS485";
  case BenchError::E_EXT485:
    return "E_EXT485";
  case BenchError::E_HEATER_OFF:
    return "E_HEATER_OFF";
  case BenchError::E_HEATER_ON:
    return "E_HEATER_ON";
  case BenchError::E_SD:
    return "E_SD";
  default:
    return "E_UNKNOWN";
  }
}

#endif
