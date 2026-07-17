#include "BenchDisplay.h"

#include <SPI.h>

#include "BancConfig.h"

#if __has_include(<Adafruit_GFX.h>) && __has_include(<Adafruit_ST7735.h>)
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#define BENCH_HAS_TFT 1
#else
#define BENCH_HAS_TFT 0
#endif

namespace
{
#if BENCH_HAS_TFT
SPIClass gDisplaySpi(BancPins::kDisplaySpiMosi, NC, BancPins::kDisplaySpiSck, BancPins::kDisplayCs);
Adafruit_ST7735 gTft(&gDisplaySpi, BancPins::kDisplayCs, BancPins::kDisplayDc, BancPins::kDisplayRst);
constexpr uint32_t kDisplaySpiHz = 15000000UL;
constexpr uint16_t kPanelWidth = 160;
constexpr uint16_t kPanelHeight = 80;
TIM_HandleTypeDef gDisplayBacklightTimer;

void configureDisplayBacklight()
{
  __HAL_RCC_TIM1_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  GPIO_InitTypeDef gpioInit = {};
  gpioInit.Pin = GPIO_PIN_10;
  gpioInit.Mode = GPIO_MODE_AF_PP;
  gpioInit.Pull = GPIO_NOPULL;
  gpioInit.Speed = GPIO_SPEED_FREQ_LOW;
  gpioInit.Alternate = GPIO_AF1_TIM1;
  HAL_GPIO_Init(GPIOE, &gpioInit);

  gDisplayBacklightTimer.Instance = TIM1;
  gDisplayBacklightTimer.Init.Prescaler = 12 - 1;
  gDisplayBacklightTimer.Init.CounterMode = TIM_COUNTERMODE_UP;
  gDisplayBacklightTimer.Init.Period = 1000 - 1;
  gDisplayBacklightTimer.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  gDisplayBacklightTimer.Init.RepetitionCounter = 0;
  gDisplayBacklightTimer.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  HAL_TIM_PWM_Init(&gDisplayBacklightTimer);

  TIM_OC_InitTypeDef ocConfig = {};
  ocConfig.OCMode = TIM_OCMODE_PWM1;
  ocConfig.Pulse = 100;
  ocConfig.OCPolarity = TIM_OCPOLARITY_HIGH;
  ocConfig.OCNPolarity = TIM_OCNPOLARITY_LOW;
  ocConfig.OCFastMode = TIM_OCFAST_DISABLE;
  ocConfig.OCIdleState = TIM_OCIDLESTATE_RESET;
  ocConfig.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  HAL_TIM_PWM_ConfigChannel(&gDisplayBacklightTimer, &ocConfig, TIM_CHANNEL_2);
  HAL_TIMEx_PWMN_Start(&gDisplayBacklightTimer, TIM_CHANNEL_2);
}

void configureDisplaySpi()
{
  RCC_PeriphCLKInitTypeDef periphClock = {};
  periphClock.PeriphClockSelection = RCC_PERIPHCLK_SPI4;
  periphClock.Spi45ClockSelection = RCC_SPI45CLKSOURCE_D2PCLK1;
  HAL_RCCEx_PeriphCLKConfig(&periphClock);

  SPI_HandleTypeDef *displayHandle = gDisplaySpi.getHandle();
  displayHandle->Init.Mode = SPI_MODE_MASTER;
  displayHandle->Init.Direction = SPI_DIRECTION_1LINE;
  displayHandle->Init.DataSize = SPI_DATASIZE_8BIT;
  displayHandle->Init.CLKPolarity = SPI_POLARITY_LOW;
  displayHandle->Init.CLKPhase = SPI_PHASE_1EDGE;
  displayHandle->Init.NSS = SPI_NSS_SOFT;
  displayHandle->Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  displayHandle->Init.FirstBit = SPI_FIRSTBIT_MSB;
  displayHandle->Init.TIMode = SPI_TIMODE_DISABLE;
  displayHandle->Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  displayHandle->Init.CRCPolynomial = 0x0;
  displayHandle->Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  displayHandle->Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
  displayHandle->Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  displayHandle->Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  displayHandle->Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  displayHandle->Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
  displayHandle->Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  displayHandle->Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  displayHandle->Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_DISABLE;
  displayHandle->Init.IOSwap = SPI_IO_SWAP_DISABLE;
  HAL_SPI_Init(displayHandle);
}

void writeDisplayByte(uint8_t value)
{
  SPI_HandleTypeDef *displayHandle = gDisplaySpi.getHandle();
  HAL_SPI_Transmit(displayHandle, &value, 1, 100);
}

void writeDisplayCommand(uint8_t command)
{
  digitalWrite(BancPins::kDisplayCs, LOW);
  digitalWrite(BancPins::kDisplayDc, LOW);
  writeDisplayByte(command);
  digitalWrite(BancPins::kDisplayCs, HIGH);
}

void writeDisplayData(const uint8_t *data, size_t length)
{
  digitalWrite(BancPins::kDisplayCs, LOW);
  digitalWrite(BancPins::kDisplayDc, HIGH);
  for (size_t index = 0; index < length; ++index)
  {
    writeDisplayByte(data[index]);
  }
  digitalWrite(BancPins::kDisplayCs, HIGH);
}

void writeDisplayRegister(uint8_t command, std::initializer_list<uint8_t> payload)
{
  writeDisplayCommand(command);
  if (payload.size() > 0)
  {
    writeDisplayData(payload.begin(), payload.size());
  }
}

void initWeActPanelRaw()
{
  gDisplaySpi.beginTransaction(SPISettings(kDisplaySpiHz, MSBFIRST, SPI_MODE0));

  writeDisplayRegister(0x01, {});
  delay(120);
  writeDisplayRegister(0x01, {});
  delay(120);

  writeDisplayRegister(0x11, {});
  delay(120);

  writeDisplayRegister(0xB1, {0x01, 0x2C, 0x2D});
  writeDisplayRegister(0xB2, {0x01, 0x2C, 0x2D});
  writeDisplayRegister(0xB3, {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D});
  writeDisplayRegister(0xB4, {0x07});
  writeDisplayRegister(0xC0, {0xA2, 0x02, 0x84});
  writeDisplayRegister(0xC1, {0xC5});
  writeDisplayRegister(0xC2, {0x0A, 0x00});
  writeDisplayRegister(0xC3, {0x8A, 0x2A});
  writeDisplayRegister(0xC4, {0x8A, 0xEE});
  writeDisplayRegister(0xC5, {0x0E});
  writeDisplayRegister(0x21, {});
  writeDisplayRegister(0x3A, {0x05});
  writeDisplayRegister(0xE0, {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D, 0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10});
  writeDisplayRegister(0xE1, {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10});
  writeDisplayRegister(0x13, {});
  writeDisplayRegister(0x29, {});
  // HannStar panel, landscape rotated 180, BGR bit set per WeAct BSP.
  writeDisplayRegister(0x36, {0xA8});

  gDisplaySpi.endTransaction();
}

void setWindowRaw(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
  const uint16_t xStart = x + 1;
  const uint16_t yStart = y + 26;
  const uint16_t xEnd = xStart + width - 1;
  const uint16_t yEnd = yStart + height - 1;

  const uint8_t columnData[] = {
      static_cast<uint8_t>(xStart >> 8),
      static_cast<uint8_t>(xStart & 0xFF),
      static_cast<uint8_t>(xEnd >> 8),
      static_cast<uint8_t>(xEnd & 0xFF),
  };
  const uint8_t rowData[] = {
      static_cast<uint8_t>(yStart >> 8),
      static_cast<uint8_t>(yStart & 0xFF),
      static_cast<uint8_t>(yEnd >> 8),
      static_cast<uint8_t>(yEnd & 0xFF),
  };

  gDisplaySpi.beginTransaction(SPISettings(kDisplaySpiHz, MSBFIRST, SPI_MODE0));
  writeDisplayCommand(0x2A);
  writeDisplayData(columnData, sizeof(columnData));
  writeDisplayCommand(0x2B);
  writeDisplayData(rowData, sizeof(rowData));
  writeDisplayCommand(0x2C);
  gDisplaySpi.endTransaction();
}

void fillScreenRaw(uint16_t color)
{
  uint8_t chunk[128];
  for (size_t index = 0; index < sizeof(chunk); index += 2)
  {
    chunk[index] = static_cast<uint8_t>(color >> 8);
    chunk[index + 1] = static_cast<uint8_t>(color & 0xFF);
  }

  setWindowRaw(0, 0, kPanelWidth, kPanelHeight);

  gDisplaySpi.beginTransaction(SPISettings(kDisplaySpiHz, MSBFIRST, SPI_MODE0));
  digitalWrite(BancPins::kDisplayCs, LOW);
  digitalWrite(BancPins::kDisplayDc, HIGH);

  size_t remainingPixels = static_cast<size_t>(kPanelWidth) * static_cast<size_t>(kPanelHeight);
  while (remainingPixels > 0)
  {
    const size_t chunkPixels = min<size_t>(remainingPixels, sizeof(chunk) / 2);
    for (size_t index = 0; index < chunkPixels * 2; ++index)
    {
      writeDisplayByte(chunk[index]);
    }
    remainingPixels -= chunkPixels;
  }

  digitalWrite(BancPins::kDisplayCs, HIGH);
  gDisplaySpi.endTransaction();
}
#endif
}

void BenchDisplay::showBootColorTest()
{
#if BENCH_HAS_TFT
  if (!BancOptions::kEnableSt7735)
  {
    return;
  }

  const uint16_t bootColors[] = {
      0xF800,
      0x07E0,
      0x001F,
  };

  initWeActPanelRaw();

  for (const uint16_t color : bootColors)
  {
    fillScreenRaw(color);
    delay(400);
  }
#endif
}

void BenchDisplay::begin()
{
#if BENCH_HAS_TFT
  if (BancOptions::kEnableSt7735)
  {
    pinMode(BancPins::kDisplayCs, OUTPUT);
    pinMode(BancPins::kDisplayDc, OUTPUT);
    digitalWrite(BancPins::kDisplayCs, HIGH);
    digitalWrite(BancPins::kDisplayDc, HIGH);

    gDisplaySpi.begin();
    configureDisplaySpi();
    configureDisplayBacklight();

    showBootColorTest();
    gTft.initR(INITR_MINI160x80_PLUGIN);
    gTft.setSPISpeed(kDisplaySpiHz);
    gTft.setRotation(1);
    gTft.fillScreen(ST77XX_BLACK);
    gTft.setTextWrap(false);
  }
#endif
  setStatus("READY", "Boot");
}

void BenchDisplay::setStatus(const char *stateText, const char *detailText)
{
  stateText_ = stateText ? stateText : "";
  detailText_ = detailText ? detailText : "";
  dirty_ = true;
}

void BenchDisplay::setMeasurements(const BenchMeasurementsSnapshot &snapshot)
{
  measurements_ = snapshot;
  dirty_ = true;
}

void BenchDisplay::setBmsActivity(const BenchBmsActivity &activity)
{
  bmsActivity_ = activity;
  dirty_ = true;
}

void BenchDisplay::setFlashProgress(uint8_t percent)
{
  flashProgressPercent_ = percent;
  dirty_ = true;
}

void BenchDisplay::setSerialMirrorEnabled(bool enabled)
{
  serialMirrorEnabled_ = enabled;
  dirty_ = true;
}

void BenchDisplay::update()
{
  if (!dirty_ && (millis() - lastRenderMs_) < 250)
  {
    return;
  }

  render();
  dirty_ = false;
  lastRenderMs_ = millis();
}

void BenchDisplay::render()
{
  if (serialMirrorEnabled_)
  {
    Serial.print("[DISPLAY] ");
    Serial.print(stateText_);
    if (detailText_.length() > 0)
    {
      Serial.print(" | ");
      Serial.print(detailText_);
    }

    Serial.print(" | 12V=");
    Serial.print(measurements_.rail12V, 2);
    Serial.print(" 3V3=");
    Serial.print(measurements_.rail3V3, 2);
    Serial.print(" I=");
    Serial.print(measurements_.heaterCurrentMa, 0);
    Serial.print("mA");

    if (bmsActivity_.successfulResponses > 0)
    {
      Serial.print(" | BMS ");
      Serial.print("0x");
      Serial.print(bmsActivity_.requestAddress, HEX);
      Serial.print("->0x");
      Serial.print(bmsActivity_.responseAddress, HEX);
      Serial.print(" #");
      Serial.print(bmsActivity_.successfulResponses);
    }

    if (flashProgressPercent_ > 0)
    {
      Serial.print(" | FLASH ");
      Serial.print(flashProgressPercent_);
      Serial.print("%");
    }

    Serial.println();
  }

#if BENCH_HAS_TFT
  if (BancOptions::kEnableSt7735)
  {
    gTft.fillScreen(ST77XX_BLACK);
    gTft.setTextSize(1);

    uint16_t stateColor = ST77XX_WHITE;
    if (stateText_ == "PASS")
    {
      stateColor = ST77XX_GREEN;
    }
    else if (stateText_ == "FAIL")
    {
      stateColor = ST77XX_RED;
    }
    else if (stateText_ == "FLASH")
    {
      stateColor = ST77XX_YELLOW;
    }
    else if (stateText_ == "BMS")
    {
      stateColor = ST77XX_CYAN;
    }

    gTft.setTextColor(stateColor);
    gTft.setCursor(2, 2);
    gTft.print(stateText_);

    gTft.setTextColor(ST77XX_WHITE);
    gTft.setCursor(2, 14);
    gTft.print(detailText_);

    gTft.setCursor(2, 28);
    gTft.print("12V ");
    gTft.print(measurements_.rail12V, 1);
    gTft.print(" 3V3 ");
    gTft.print(measurements_.rail3V3, 1);

    gTft.setCursor(2, 40);
    gTft.print("I ");
    gTft.print(measurements_.heaterCurrentMa, 0);
    gTft.print("mA");

    gTft.setCursor(2, 52);
    gTft.print("BMS ");
    gTft.print("0x");
    gTft.print(bmsActivity_.requestAddress, HEX);
    gTft.print(">");
    gTft.print("0x");
    gTft.print(bmsActivity_.responseAddress, HEX);
    gTft.print(" #");
    gTft.print(bmsActivity_.successfulResponses);

    if (flashProgressPercent_ > 0)
    {
      gTft.setCursor(2, 64);
      gTft.print("FLASH ");
      gTft.print(flashProgressPercent_);
      gTft.print("%");
    }
  }
#endif
}
