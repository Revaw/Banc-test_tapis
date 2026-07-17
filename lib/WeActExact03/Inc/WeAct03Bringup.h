/**
  ******************************************************************************
  * @file    WeAct03Bringup.h
  * @brief   C facade for the imported WeAct 0.96 inch ST7735 BSP.
  ******************************************************************************
  */

#ifndef WEACT03_BRINGUP_H
#define WEACT03_BRINGUP_H

/* Includes ------------------------------------------------------------------*/
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  Initialize HAL clocks, GPIO, SPI4, TIM1 PWM and LCD controller.
  */
bool WeAct03_Begin(void);

/**
  * @brief  Service lightweight board tasks owned by the WeAct BSP wrapper.
  */
void WeAct03_Loop(void);

/**
  * @brief  Fill the whole display with a 16-bit RGB565 color.
  */
void WeAct03_Clear(uint16_t color);

/**
  * @brief  Draw the standard bench status screen with a progress bar.
  */
void WeAct03_ShowStatus(const char *title,
                        uint16_t titleColor,
                        const char *line1,
                        const char *line2,
                        uint8_t progressPercent);

/**
  * @brief  Draw the standard bench message screen without a progress bar.
  */
void WeAct03_ShowMessage(const char *title,
                         uint16_t titleColor,
                         const char *line1,
                         const char *line2);

/**
  * @brief  Set display backlight duty cycle from 0 to 100 percent.
  */
void WeAct03_SetBacklightPercent(uint8_t percent);

#ifdef __cplusplus
}
#endif

#endif
