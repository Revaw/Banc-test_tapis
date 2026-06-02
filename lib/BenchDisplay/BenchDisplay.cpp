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
SPIClass gDisplaySpi;
Adafruit_ST7735 gTft(&gDisplaySpi, BancPins::kDisplayCs, BancPins::kDisplayDc, BancPins::kDisplayRst);
#endif
}

void BenchDisplay::begin()
{
#if BENCH_HAS_TFT
  if (BancOptions::kEnableSt7735)
  {
    pinMode(BancPins::kDisplayBacklight, OUTPUT);
    digitalWrite(BancPins::kDisplayBacklight, HIGH);

    gDisplaySpi.setMOSI(BancPins::kDisplaySpiMosi);
    gDisplaySpi.setSCLK(BancPins::kDisplaySpiSck);
    gDisplaySpi.begin();

    gTft.initR(INITR_MINI160x80_PLUGIN);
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
