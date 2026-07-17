/**
  ******************************************************************************
  * @file    BancTestBenchApp.h
  * @brief   Legacy manual bench application entry points.
  ******************************************************************************
  */

#ifndef BANC_TEST_BENCH_APP_H
#define BANC_TEST_BENCH_APP_H

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  Initialize the legacy manual bench application.
  * @note   The active firmware is currently driven from src/main.cpp.
  */
void setupBancTestBenchApplication();

/**
  * @brief  Execute one legacy manual bench application tick.
  */
void loopBancTestBenchApplication();

#endif
