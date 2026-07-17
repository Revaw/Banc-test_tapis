/**
  ******************************************************************************
  * @file    BenchDisplay.h
  * @brief   Legacy bench display and serial mirror interface.
  ******************************************************************************
  */

#ifndef BENCH_DISPLAY_H
#define BENCH_DISPLAY_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>

#include "BenchBmsSimulator.h"
#include "BenchTypes.h"

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  Legacy display adapter for the older BancTestBenchApp path.
  *
  * The active firmware uses the WeActExact03 wrapper directly. This class
  * remains available if the manual serial-command bench application is re-used.
  */
class BenchDisplay
{
public:
  /**
    * @brief  Initialize the TFT path when the optional display stack is present.
    */
  void begin();

  /**
    * @brief  Update the main state/detail text.
    */
  void setStatus(const char *stateText, const char *detailText);

  /**
    * @brief  Provide latest measured rails and current for rendering.
    */
  void setMeasurements(const BenchMeasurementsSnapshot &snapshot);

  /**
    * @brief  Provide latest BMS simulator activity for diagnostics.
    */
  void setBmsActivity(const BenchBmsActivity &activity);

  /**
    * @brief  Set flash progress percentage shown during ESP programming.
    */
  void setFlashProgress(uint8_t percent);

  /**
    * @brief  Enable or disable Serial output from the display adapter.
    */
  void setSerialMirrorEnabled(bool enabled);

  /**
    * @brief  Render if data changed or refresh interval elapsed.
    */
  void update();

private:
  /* Private functions -------------------------------------------------------*/
  void showBootColorTest();
  void render();

  /* Private variables -------------------------------------------------------*/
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
