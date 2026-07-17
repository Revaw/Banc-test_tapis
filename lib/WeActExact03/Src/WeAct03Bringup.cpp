#include "WeAct03Bringup.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "main.h"
#include "rtc.h"
#include "spi.h"
#include "tim.h"
#include "gpio.h"
#ifdef __cplusplus
extern "C" {
#endif
#include "lcd.h"
#ifdef __cplusplus
}
#endif

#ifdef Error_Handler
#undef Error_Handler
#endif

extern "C" void _Error_Handler(const char *, int);

namespace
{
const uint16_t kStatusBg = BLACK;
const uint16_t kStatusText = WHITE;
const uint16_t kAccent = CYAN;

void MPU_Config()
{
  MPU_Region_InitTypeDef mpuInit = {0};

  HAL_MPU_Disable();

  mpuInit.Enable = MPU_REGION_ENABLE;
  mpuInit.Number = MPU_REGION_NUMBER0;
  mpuInit.BaseAddress = QSPI_BASE;
  mpuInit.Size = MPU_REGION_SIZE_256MB;
  mpuInit.AccessPermission = MPU_REGION_NO_ACCESS;
  mpuInit.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  mpuInit.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  mpuInit.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
  mpuInit.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  mpuInit.TypeExtField = MPU_TEX_LEVEL1;
  mpuInit.SubRegionDisable = 0x00;
  HAL_MPU_ConfigRegion(&mpuInit);

  mpuInit.Enable = MPU_REGION_ENABLE;
  mpuInit.Number = MPU_REGION_NUMBER1;
  mpuInit.BaseAddress = QSPI_BASE;
  mpuInit.Size = MPU_REGION_SIZE_8MB;
  mpuInit.AccessPermission = MPU_REGION_PRIV_RO;
  mpuInit.IsBufferable = MPU_ACCESS_BUFFERABLE;
  mpuInit.IsCacheable = MPU_ACCESS_CACHEABLE;
  mpuInit.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
  mpuInit.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
  mpuInit.TypeExtField = MPU_TEX_LEVEL1;
  mpuInit.SubRegionDisable = 0x00;
  HAL_MPU_ConfigRegion(&mpuInit);

  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

void CPU_CACHE_Enable()
{
  SCB_EnableICache();
  SCB_EnableDCache();
}

void LED_Blink(uint32_t highDelay, uint32_t lowDelay)
{
  HAL_GPIO_WritePin(E3_GPIO_Port, E3_Pin, GPIO_PIN_SET);
  HAL_Delay(highDelay - 1U);
  HAL_GPIO_WritePin(E3_GPIO_Port, E3_Pin, GPIO_PIN_RESET);
  HAL_Delay(lowDelay - 1U);
}

void RTC_CalendarShow(RTC_DateTypeDef *date, RTC_TimeTypeDef *time)
{
  HAL_RTC_GetTime(&hrtc, time, RTC_FORMAT_BIN);
  HAL_RTC_GetDate(&hrtc, date, RTC_FORMAT_BIN);
}

void DrawLabel(uint16_t x, uint16_t y, uint16_t color, uint8_t size, const char *text)
{
  POINT_COLOR = color;
  BACK_COLOR = kStatusBg;
  LCD_ShowString(x, y, 160, size, size, reinterpret_cast<uint8_t *>(const_cast<char *>(text)));
}

void DrawProgressBar(uint8_t percent, uint16_t color)
{
  const uint16_t barX = 8;
  const uint16_t barY = 66;
  const uint16_t barW = 144;
  const uint16_t barH = 10;
  const uint16_t filled = static_cast<uint16_t>((static_cast<uint32_t>(barW) * percent) / 100U);
  char progressText[20];

  ST7735_LCD_Driver.DrawHLine(&st7735_pObj, barX, barY, barW, WHITE);
  ST7735_LCD_Driver.DrawHLine(&st7735_pObj, barX, barY + barH - 1, barW, WHITE);
  ST7735_LCD_Driver.DrawVLine(&st7735_pObj, barX, barY, barH, WHITE);
  ST7735_LCD_Driver.DrawVLine(&st7735_pObj, barX + barW - 1, barY, barH, WHITE);
  if (filled > 0)
  {
    ST7735_LCD_Driver.FillRect(&st7735_pObj, barX + 1, barY + 1, filled - (filled == barW ? 2 : 1), barH - 2, color);
  }
  if (filled < (barW - 1))
  {
    ST7735_LCD_Driver.FillRect(&st7735_pObj,
                               barX + 1 + filled,
                               barY + 1,
                               (barW - 2) - filled,
                               barH - 2,
                               BLACK);
  }

  snprintf(progressText, sizeof(progressText), "PROGRESS %u%%", percent);
  DrawLabel(18, 50, kStatusText, 12, progressText);
}

void DrawStatusScreen(const char *title,
                      uint16_t titleColor,
                      const char *line1,
                      const char *line2,
                      uint8_t progressPercent,
                      bool showProgress)
{
  ST7735_LCD_Driver.FillRect(&st7735_pObj, 0, 0, ST7735Ctx.Width, ST7735Ctx.Height, kStatusBg);
  DrawLabel(8, 4, kAccent, 16, "TEST BENCH");
  DrawLabel(8, 22, titleColor, 16, title != nullptr ? title : "");
  DrawLabel(8, 40, kStatusText, 12, line1 != nullptr ? line1 : "");
  DrawLabel(8, 54, kStatusText, 12, line2 != nullptr ? line2 : "");

  if (showProgress)
  {
    DrawProgressBar(progressPercent, titleColor);
  }
}

bool gStarted = false;
} // namespace

extern "C" void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY))
  {
  }

  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE | RCC_OSCILLATORTYPE_LSE;
  osc.HSEState = RCC_HSE_ON;
  osc.LSEState = RCC_LSE_ON;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLM = 5;
  osc.PLL.PLLN = 96;
  osc.PLL.PLLP = 2;
  osc.PLL.PLLQ = 2;
  osc.PLL.PLLR = 2;
  osc.PLL.PLLRGE = RCC_PLL1VCIRANGE_2;
  osc.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  osc.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK)
  {
    _Error_Handler(__FILE__, __LINE__);
  }

  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 |
                  RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.SYSCLKDivider = RCC_SYSCLK_DIV1;
  clk.AHBCLKDivider = RCC_HCLK_DIV2;
  clk.APB3CLKDivider = RCC_APB3_DIV1;
  clk.APB1CLKDivider = RCC_APB1_DIV1;
  clk.APB2CLKDivider = RCC_APB2_DIV1;
  clk.APB4CLKDivider = RCC_APB4_DIV1;

  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_1) != HAL_OK)
  {
    _Error_Handler(__FILE__, __LINE__);
  }
}

bool WeAct03_Begin(void)
{
  if (gStarted)
  {
    return true;
  }

  MPU_Config();
  CPU_CACHE_Enable();
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_RTC_Init();
  MX_SPI4_Init();
  MX_TIM1_Init();
  LCD_Test();
  LCD_Light(100, 60);
  DrawStatusScreen("READY", CYAN, "SYSTEM INIT OK", "WAIT CARD INSERT", 0, false);

  gStarted = true;
  return true;
}

void WeAct03_Loop(void)
{
  LED_Blink(3, 500);
}

void WeAct03_Clear(uint16_t color)
{
  ST7735_LCD_Driver.FillRect(&st7735_pObj, 0, 0, ST7735Ctx.Width, ST7735Ctx.Height, color);
}

void WeAct03_ShowStatus(const char *title,
                        uint16_t titleColor,
                        const char *line1,
                        const char *line2,
                        uint8_t progressPercent)
{
  DrawStatusScreen(title, titleColor, line1, line2, progressPercent, true);
}

void WeAct03_ShowMessage(const char *title,
                         uint16_t titleColor,
                         const char *line1,
                         const char *line2)
{
  DrawStatusScreen(title, titleColor, line1, line2, 0, false);
}

void WeAct03_SetBacklightPercent(uint8_t percent)
{
  LCD_Light(100, std::min<uint8_t>(percent, 100));
}
