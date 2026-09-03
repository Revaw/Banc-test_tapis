/**
  ******************************************************************************
  * @file    main.cpp
  * @brief   Automatic power validation and ESP32-C3 programming application.
  *
  * This file contains the active bench firmware entry point. The application
  * validates the tapis board presence, executes the 42 V power-up sequence,
  * logs rail diagnostics to the onboard microSD, and keeps the ESP32-C3 flash
  * sequence ready for a later integration step.
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>
#include <cstdio>
#include <cstring>

#include "BancConfig.h"
#include "BenchBmsSimulator.h"
#include "BenchMeasurements.h"
#include "BenchPowerControl.h"
#include "BenchSdCard.h"
#include "Esp32Programmer.h"
#include "ModbusLib.h"
#include "WeAct03Bringup.h"

namespace
{
/* Private variables ---------------------------------------------------------*/
/**
  * @brief UART used to drive the ESP32-C3 UART0 bootloader.
  *
  * On the current schematic PA9/PA10 are shared by the debug console and the
  * ESP32-C3 programming link. Reusing the core `Serial` instance avoids
  * switching two HardwareSerial objects on the same STM32 USART peripheral.
 */
HardwareSerial &gEspSerial = Serial;

/**
  * @brief UART used by the bench to simulate the battery-side BMS network.
  *
  * Schematic mapping:
  * - RS485_RO -> PA3 -> STM32 RX
  * - RS485_DI -> PA4 -> STM32 TX
  * - RS485_RE_DE -> PB0 -> half-duplex direction
  */
HardwareSerial gBmsSerial(BancPins::kBmsUartRx, BancPins::kBmsUartTx);
// Reception du simulateur BMS sur le cablage EXT (net RS485_RO2 -> PB15,
// USART1). L USART1 sert d abord au flash ESP (PA9/PA10) : ce port n est
// donc initialise qu A L ENTREE du test BMS, une fois le flash termine.
HardwareSerial gExtSimSerial(BancPins::kExtUartRx, PB_14);
// Emission des reponses du simulateur en USART3 materiel sur PD8 (net
// RS485_DI2). PD9 (RX USART3, non cable) ne sert qu a initialiser le port.
HardwareSerial gSimTxSerial(PD_9, BancPins::kExtUartTx);
// Radiographie : fronts electriques bruts vus sur PB15 (RO2), sans UART.
volatile uint32_t gExtEdgeCount = 0;
void onExtEdge() { gExtEdgeCount++; }

/* Private constants ---------------------------------------------------------*/
constexpr uint16_t kColorRed = 0xF800;
constexpr uint16_t kColorGreen = 0x07E0;
constexpr uint16_t kColorYellow = 0xFFE0;
constexpr uint16_t kColorCyan = 0x07FF;
constexpr const char *kFirmwarePath = "/firmware.bin";
constexpr const char *kCompressedFirmwarePath = "/firmware.z";
constexpr const char *kLogPath = "/bench_log.txt";
constexpr const char *kPowerCsvPath = "/power_debug.csv";
constexpr const char *kFlashDiagPath = "/flash_diag.txt";

/* Private types -------------------------------------------------------------*/
/**
  * @brief Automatic bench state-machine states.
  */
enum class AutoState : uint8_t
{
  /** Waiting for a tapis board to be inserted. */
  Idle,
  /** Short confirmation delay to avoid reacting to contact bounce. */
  DebounceCard,
  /** Executes the 42 V bring-up sequence and rail validation. */
  PowerRamp,
  /** Reserved state for the prepared ESP32-C3 flash sequence. */
  Flashing,
  /** Simulate the battery BMS and wait for a valid request from the tapis card. */
  TestBms,
  /** Keeps the verdict visible until the operator removes the tested board. */
  WaitRemove,
};

/**
  * @brief Main automatic application used by the current firmware image.
  *
  * The class is intentionally self-contained so setup()/loop() only delegate to
  * begin()/update(). Hardware access remains split into modules for power,
  * measurements, SD logging, display and prepared ESP flashing.
  */
class BenchAutoFlashApp
{
public:
  /**
    * @brief  Construct the bench application and register ESP flash callbacks.
    */
  BenchAutoFlashApp()
      : programmer_(gEspSerial, BancPins::kEspBootDrive, BancPins::kEspResetDrive, sdCard_)
  {
    programmer_.setProgressCallback(&BenchAutoFlashApp::onFlashProgressThunk, this);
    programmer_.setStatusCallback(&BenchAutoFlashApp::onFlashStatusThunk, this);
    modbus_port_init(&bmsPort_, &gBmsSerial, BancPins::kBmsDeRe, BancSerial::kRs485BmsBaud);
    bmsSimulator_.setListenOnly(false);
  }

  /**
    * @brief  Initialize board services and put the bench in ready state.
    */
  void begin()
  {
    // Bring all controlled outputs into a known state before enabling display
    // and SD logs. The 42 V path is forced off inside BenchPowerControl::begin().
    pinMode(BancPins::kUserLed, OUTPUT);
    digitalWrite(BancPins::kUserLed, LOW);

    power_.begin();
    measurements_.begin();
    sdCard_.begin();
    modbus_port_begin(&bmsPort_);
    bmsSimulator_.begin(&bmsPort_);
    programmer_.begin();
    WeAct03_Begin();
    WeAct03_SetBacklightPercent(90);
    logEvent("BOOT", "POWER TEST APP START");
    writeLogBanner();

    if (BancOptions::kForcePowerOnForMultimeter)
    {
      // Diagnostic mode intentionally energizes the tapis output immediately.
      // It is used only to measure 42 V nominal, 12 V and 3.3 V with a multimeter.
      power_.setTestPowerEnabled(true);
      WeAct03_ShowMessage("FORCE ON", kColorYellow, "42V ENABLED", "MULTIMETER MODE");
      logEvent("DIAG", "FORCE POWER ON", "MULTIMETER MODE");
      return;
    }

    showIdleScreen();
  }

  /**
    * @brief  Execute one cooperative application tick.
    */
  void update()
  {
    // Cooperative state machine: display and heartbeat are serviced every loop.
    updateHeartbeat();
    WeAct03_Loop();

    if (BancOptions::kForcePowerOnForMultimeter)
    {
      handleForcePowerOnMode();
      return;
    }

    switch (state_)
    {
    case AutoState::Idle:
      handleIdle();
      break;
    case AutoState::DebounceCard:
      handleDebounce();
      break;
    case AutoState::PowerRamp:
      handlePowerRamp();
      break;
    case AutoState::Flashing:
      runFlashSequence();
      break;
    case AutoState::TestBms:
      handleBmsTest();
      break;
    case AutoState::WaitRemove:
      handleWaitRemove();
      break;
    }
  }

private:
  static constexpr unsigned long kCardDebounceMs = 600;
  static constexpr unsigned long kPassDisplayMs = 500;
  /** Samples taken during precheck/ramp are throttled to keep SD logs readable. */
  static constexpr unsigned long kPowerSampleIntervalMs = 100;
  /** Diagnostic force-on logs are slower to avoid filling the SD card. */
  static constexpr unsigned long kForcePowerLogIntervalMs = 2000;
  /** Flash diagnostic events are buffered while /firmware.bin is open. */
  static constexpr size_t kFlashDiagCapacity = 32;

  /**
    * @brief  Format a floating-point voltage for display and SD logs.
    * @param  value Floating-point value to convert.
    * @param  dest Output buffer.
    * @param  capacity Output buffer capacity in bytes.
    */
  void formatVolts(float value, char *dest, size_t capacity) const
  {
    // Some embedded printf builds omit float formatting. dtostrf keeps voltage
    // logs readable on STM32 Arduino without enabling heavy printf options.
    if (dest == nullptr || capacity == 0)
    {
      return;
    }

    dtostrf(static_cast<double>(value), 0, 2, dest);
    while (*dest == ' ')
    {
      memmove(dest, dest + 1, strlen(dest));
    }
  }

  /**
    * @brief  Start a new log session and write CSV headers/configuration.
    */
  void writeLogBanner()
  {
    // A fresh CSV header on each boot makes the SD card immediately usable for
    // bench-side debugging without any manual post-processing.
    logEvent("BOOT", "SESSION START");
    sdCard_.appendLine(kPowerCsvPath, "");
    sdCard_.appendLine(kPowerCsvPath, "ms,stage,card_present,power_on,raw12,raw3v3,rawheater,v12,v3v3,heater_ma,note");

    char configLine1[96];
    char configLine2[96];
    char rail12OffText[16];
    char rail3v3OffText[16];
    char rail12MinText[16];
    char rail12MaxText[16];
    char rail3v3MinText[16];
    char rail3v3MaxText[16];

    formatVolts(BancThresholds::kRail12VOffMax, rail12OffText, sizeof(rail12OffText));
    formatVolts(BancThresholds::kRail3V3OffMax, rail3v3OffText, sizeof(rail3v3OffText));
    formatVolts(BancThresholds::kRail12VMin, rail12MinText, sizeof(rail12MinText));
    formatVolts(BancThresholds::kRail12VMax, rail12MaxText, sizeof(rail12MaxText));
    formatVolts(BancThresholds::kRail3V3Min, rail3v3MinText, sizeof(rail3v3MinText));
    formatVolts(BancThresholds::kRail3V3Max, rail3v3MaxText, sizeof(rail3v3MaxText));

    snprintf(configLine1,
             sizeof(configLine1),
             "12V_OFF<=%s 3V3_OFF<=%s",
             rail12OffText,
             rail3v3OffText);
    snprintf(configLine2,
             sizeof(configLine2),
             "12V[%s..%s] 3V3[%s..%s]",
             rail12MinText,
             rail12MaxText,
             rail3v3MinText,
             rail3v3MaxText);
    logEvent("CFG", configLine1, configLine2);
  }

  /**
    * @brief  Write one rail diagnostic sample to text and CSV logs.
    * @param  stage Human-readable sequence stage.
    * @param  snapshot Measurement sample to persist.
    * @param  elapsedMs Elapsed time in the current state.
    * @param  note Optional diagnostic note for CSV output.
    */
  void logPowerSnapshot(const char *stage,
                        const BenchMeasurementsSnapshot &snapshot,
                        unsigned long elapsedMs,
                        const char *note = nullptr)
  {
    // Text log is easy to read on-device, CSV keeps the raw ADC values needed
    // to validate scaling and thresholds after a failed power sequence.
    char textLine1[96];
    char textLine2[96];
    char csvLine[192];
    char rail12Text[16];
    char rail3v3Text[16];
    char heaterText[16];

    formatVolts(snapshot.rail12V, rail12Text, sizeof(rail12Text));
    formatVolts(snapshot.rail3V3, rail3v3Text, sizeof(rail3v3Text));
    formatVolts(snapshot.heaterCurrentMa, heaterText, sizeof(heaterText));

    snprintf(textLine1,
             sizeof(textLine1),
             "t=%lums PWR=%s CARD=%s",
             elapsedMs,
             power_.isTestPowerEnabled() ? "ON" : "OFF",
             snapshot.cardPresent ? "YES" : "NO");
    snprintf(textLine2,
             sizeof(textLine2),
             "12V %sV[%u] 3V3 %sV[%u]",
             rail12Text,
             snapshot.raw12VAdc,
             rail3v3Text,
             snapshot.raw3V3Adc);
    logEvent(stage, textLine1, textLine2);

    snprintf(csvLine,
             sizeof(csvLine),
             "%lu,%s,%u,%u,%u,%u,%u,%s,%s,%s,%s",
             static_cast<unsigned long>(millis()),
             stage != nullptr ? stage : "",
             snapshot.cardPresent ? 1U : 0U,
             power_.isTestPowerEnabled() ? 1U : 0U,
             snapshot.raw12VAdc,
             snapshot.raw3V3Adc,
             snapshot.rawHeaterAdc,
             rail12Text,
             rail3v3Text,
             heaterText,
             note != nullptr ? note : "");
    const BenchSdResult csvResult = sdCard_.appendLine(kPowerCsvPath, csvLine);
    (void)csvResult;
  }

  /**
    * @brief  Rate-limit power diagnostic samples during precheck/ramp.
    */
  void maybeLogPowerSample(const char *stage,
                           const BenchMeasurementsSnapshot &snapshot,
                           unsigned long elapsedMs,
                           const char *note = nullptr)
  {
    // During ramp we do not log every loop iteration; the 100 ms cadence is
    // enough to see rail evolution without filling the SD card with duplicates.
    if ((millis() - lastPowerSampleLogMs_) < kPowerSampleIntervalMs)
    {
      return;
    }

    lastPowerSampleLogMs_ = millis();
    logPowerSnapshot(stage, snapshot, elapsedMs, note);
  }

  /**
    * @brief  Reset the RAM flash diagnostic buffer before one flash attempt.
    */
  void resetFlashDiagnostics()
  {
    flashDiagCount_ = 0;
    flashDiagOverflow_ = false;
    memset(flashDiag_, 0, sizeof(flashDiag_));
  }

  /**
    * @brief  Record one flash diagnostic event without touching the SD card.
    */
  void bufferFlashDiagnostic(const char *stage, const char *detail)
  {
    if (flashDiagCount_ >= kFlashDiagCapacity)
    {
      flashDiagOverflow_ = true;
      return;
    }

    snprintf(flashDiag_[flashDiagCount_],
             sizeof(flashDiag_[flashDiagCount_]),
             "[%10lu] FLASHDBG | %s | %s | %u%%",
             static_cast<unsigned long>(millis()),
             stage != nullptr ? stage : "",
             detail != nullptr ? detail : "",
             lastFlashProgressPercent_);
    ++flashDiagCount_;
  }

  /**
    * @brief  Persist buffered flash diagnostics after the firmware file closes.
    */
  void flushFlashDiagnostics(EspProgramResult result)
  {
    char header[96];
    snprintf(header,
             sizeof(header),
             "RESULT %s | %s",
             Esp32Programmer::resultToString(result),
             programmer_.lastErrorText());
    logEvent("FLASHDIAG", "BEGIN", header);
    sdCard_.appendLine(kFlashDiagPath, "");
    sdCard_.appendLine(kFlashDiagPath, "=== FLASH SESSION ===");
    sdCard_.appendLine(kFlashDiagPath, header);

    for (size_t i = 0; i < flashDiagCount_; ++i)
    {
      sdCard_.appendLine(kLogPath, flashDiag_[i]);
      sdCard_.appendLine(kFlashDiagPath, flashDiag_[i]);
    }

    if (flashDiagOverflow_)
    {
      logEvent("FLASHDIAG", "OVERFLOW", "some events dropped");
      sdCard_.appendLine(kFlashDiagPath, "OVERFLOW | some events dropped");
    }

    logEvent("FLASHDIAG", "END", header);
  }

  /**
    * @brief  Keep the tapis power output enabled for multimeter measurements.
    */
  void handleForcePowerOnMode()
  {
    // This mode deliberately bypasses PASS/FAIL and never calls fail(), because
    // the goal is to keep the hardware powered while the operator measures the
    // real 42 V nominal, 12 V and 3.3 V rails with external instruments.
    power_.setTestPowerEnabled(true);

    const unsigned long now = millis();
    if ((now - lastForcePowerLogMs_) < kForcePowerLogIntervalMs)
    {
      return;
    }

    lastForcePowerLogMs_ = now;
    const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
    char rail12Text[16];
    char rail3v3Text[16];
    char line1[32];
    char line2[32];

    formatVolts(snapshot.rail12V, rail12Text, sizeof(rail12Text));
    formatVolts(snapshot.rail3V3, rail3v3Text, sizeof(rail3v3Text));
    snprintf(line1, sizeof(line1), "12V %sV", rail12Text);
    snprintf(line2, sizeof(line2), "3V3 %sV", rail3v3Text);

    WeAct03_ShowMessage("FORCE ON", kColorYellow, line1, line2);
    logPowerSnapshot("DIAG_FORCE_ON", snapshot, now, "multimeter mode");
  }

  /**
    * @brief  Build the error detail shown when rails are not low before power-on.
    */
  void buildPrecheckFailDetail(const BenchMeasurementsSnapshot &snapshot, char *dest, size_t capacity) const
  {
    // Include both engineering values and raw ADC counts. The raw counts are
    // essential when deciding whether a failure is hardware or calibration.
    char rail12Text[16];
    char rail3v3Text[16];

    formatVolts(snapshot.rail12V, rail12Text, sizeof(rail12Text));
    formatVolts(snapshot.rail3V3, rail3v3Text, sizeof(rail3v3Text));
    snprintf(dest,
             capacity,
             "12V %s[%u] 3V3 %s[%u]",
             rail12Text,
             snapshot.raw12VAdc,
             rail3v3Text,
             snapshot.raw3V3Adc);
  }

  /**
    * @brief  Build the error detail shown when a powered rail is out of range.
    */
  void buildRailFailDetail(const BenchMeasurementsSnapshot &snapshot,
                           bool rail12Valid,
                           bool rail3v3Valid,
                           char *dest,
                           size_t capacity) const
  {
    if (!rail12Valid)
    {
      char rail12Text[16];

      formatVolts(snapshot.rail12V, rail12Text, sizeof(rail12Text));
      snprintf(dest,
               capacity,
               "12V %sV raw=%u",
               rail12Text,
               snapshot.raw12VAdc);
      return;
    }

    if (!rail3v3Valid)
    {
      char rail3v3Text[16];

      formatVolts(snapshot.rail3V3, rail3v3Text, sizeof(rail3v3Text));
      snprintf(dest,
               capacity,
               "3V3 %sV raw=%u",
               rail3v3Text,
               snapshot.raw3V3Adc);
      return;
    }

    snprintf(dest, capacity, "RAILS INVALID");
  }

  /**
    * @brief  Wait for tapis board insertion.
    */
  void handleIdle()
  {
    // Step 1: detect the inserted tapis board before touching the power path.
    if (measurements_.isCardPresent())
    {
      state_ = AutoState::DebounceCard;
      stateSinceMs_ = millis();
      WeAct03_ShowMessage("CARD?", kColorYellow, "CARD DETECTED", "DEBOUNCE...");
      logEvent("STEP1", "CARD DETECTED");
    }
  }

  /**
    * @brief  Confirm card presence before starting the power sequence.
    */
  void handleDebounce()
  {
    // Contact insertion is mechanical, so the board must remain present for the
    // debounce window before the bench starts the power sequence.
    if (!measurements_.isCardPresent())
    {
      state_ = AutoState::Idle;
      showIdleScreen();
      logEvent("CARD", "DETECT CANCELED");
      return;
    }

    if ((millis() - stateSinceMs_) < kCardDebounceMs)
    {
      return;
    }

    power_.setTestPowerEnabled(false);
    state_ = AutoState::PowerRamp;
    stateSinceMs_ = millis();
    lastPowerSampleLogMs_ = 0;
    WeAct03_ShowMessage("POWER", kColorCyan, "42V OFF", "PRECHECK RAILS...");
    logEvent("STEP2", "POWER_42V_EN OFF");
    logEvent("STEP3", "CHECK 12V/3V3 LOW");
  }

  /**
    * @brief  Execute steps 2 to 7 of the requested 42 V bring-up sequence.
    */
  void handlePowerRamp()
  {
    // Steps 2 to 7 are kept in one state so the timing of OFF precheck, enable,
    // ramp and final rail validation is easy to audit from one function.
    if (!measurements_.isCardPresent())
    {
      fail("E_CARD", "CARD REMOVED");
      return;
    }

    if (BancOptions::kEnforcePowerRampSequence && !power_.isTestPowerEnabled())
    {
      handlePowerPrecheck();
      return;
    }

    if ((millis() - stateSinceMs_) < BancTimeouts::kPowerRampMs)
    {
      const unsigned long elapsed = millis() - stateSinceMs_;
      const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
      char railsLine1[32];
      char railsLine2[32];
      char rail12Text[16];
      char rail3v3Text[16];

      formatVolts(snapshot.rail12V, rail12Text, sizeof(rail12Text));
      formatVolts(snapshot.rail3V3, rail3v3Text, sizeof(rail3v3Text));
      snprintf(railsLine1, sizeof(railsLine1), "12V %sV", rail12Text);
      snprintf(railsLine2, sizeof(railsLine2), "3V3 %sV", rail3v3Text);

      // Step 5:
      // while the high-side rises, keep sampling and logging the raw ADC counts
      // so hardware issues can be distinguished from scaling mistakes.
      WeAct03_ShowMessage("POWER", kColorCyan, "RAMP + STABILIZE", railsLine1);
      maybeLogPowerSample("STEP5_RAMP", snapshot, elapsed, "high-side rising");
      return;
    }

    const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
    char railsLine1[32];
    char railsLine2[32];
    char rail12Text[16];
    char rail3v3Text[16];

    formatVolts(snapshot.rail12V, rail12Text, sizeof(rail12Text));
    formatVolts(snapshot.rail3V3, rail3v3Text, sizeof(rail3v3Text));
    snprintf(railsLine1, sizeof(railsLine1), "12V %sV", rail12Text);
    snprintf(railsLine2, sizeof(railsLine2), "3V3 %sV", rail3v3Text);
    WeAct03_ShowMessage("RAILS", kColorCyan, railsLine1, railsLine2);
    logPowerSnapshot("STEP6_STABLE", snapshot, millis() - stateSinceMs_, "stabilization timeout reached");

    if (!snapshot.cardPresent)
    {
      fail("E_CARD", "CARD ABSENT");
      return;
    }

    if (!power_.isPowerGood())
    {
      fail("E_PWR", "42V POWER BAD");
      return;
    }

    const bool rail12Valid =
        snapshot.rail12V >= BancThresholds::kRail12VMin &&
        snapshot.rail12V <= BancThresholds::kRail12VMax;
    const bool rail3v3Valid =
        snapshot.rail3V3 >= BancThresholds::kRail3V3Min &&
        snapshot.rail3V3 <= BancThresholds::kRail3V3Max;

    if (!rail12Valid || !rail3v3Valid)
    {
      // Step 7:
      // any out-of-range rail must drop power immediately to avoid stressing
      // the tapis board during bring-up.
      char failDetail[48];
      buildRailFailDetail(snapshot, rail12Valid, rail3v3Valid, failDetail, sizeof(failDetail));
      logEvent("STEP7", "CUT POWER: RAIL OOT", failDetail);
      if (!BancOptions::kBypassRailValidationForFlashTest)
      {
        fail(!rail12Valid ? "E_12V" : "E_3V3", failDetail);
        return;
      }

      WeAct03_ShowMessage("WARN", kColorYellow, railsLine1, "RAILS BYPASS -> FLASH");
      logEvent("WARN", "RAILS BYPASS", railsLine1);
      logEvent("WARN", "RAILS BYPASS", railsLine2);
      delay(700);
    }

    if (!BancOptions::kEnableAutoFlashAfterPowerValidation)
    {
      logEvent("STEP7", "RAILS OK -> PASS");
      logEvent("FLASH", "SEQUENCE READY - NOT STARTED");
      pass("POWER OK", "RAILS IN RANGE");
      return;
    }

    state_ = AutoState::Flashing;
    stateSinceMs_ = millis();
    WeAct03_ShowStatus("FLASH", kColorYellow, "BOOTLOADER", "BIN CHECK...", 0);
    logEvent("FLASH", "START");
  }

  /**
    * @brief  Execute the OFF-state rail precheck before enabling 42 V.
    */
  void handlePowerPrecheck()
  {
    const unsigned long elapsed = millis() - stateSinceMs_;
    const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();

    // Step 2 -> 3:
    // keep 42 V off, let the analog filters settle, then record any residual
    // rails. Current hardware accepts these residuals as diagnostic noise; the
    // final verdict is made only after the 42 V path is enabled.
    WeAct03_ShowMessage("POWER", kColorCyan, "42V OFF", "PRECHECK RAILS...");
    maybeLogPowerSample("STEP3_PRECHECK", snapshot, elapsed, "verify rails near zero");
    if (elapsed < BancTimeouts::kPowerPrecheckSettleMs)
    {
      return;
    }

    logPowerSnapshot("STEP3_PRECHECK_DONE", snapshot, elapsed, "settle complete");
    if (snapshot.rail12V > BancThresholds::kRail12VOffMax ||
        snapshot.rail3V3 > BancThresholds::kRail3V3OffMax)
    {
      char failDetail[48];
      buildPrecheckFailDetail(snapshot, failDetail, sizeof(failDetail));
      if (BancOptions::kFailOnOffStateResidualRails)
      {
        logEvent("STEP3", "PRECHECK FAIL", failDetail);
        fail("E_PRECHK", failDetail);
        return;
      }

      logEvent("STEP3", "PRECHECK WARN", failDetail);
      WeAct03_ShowMessage("POWER", kColorYellow, "RESIDUAL RAILS", "CONTINUE TEST");
      delay(250);
    }

    // Step 4 -> 5:
    // enable the high-side and restart the timer so the next phase only
    // measures the powered ramp/stabilization window.
    power_.setTestPowerEnabled(true);
    stateSinceMs_ = millis();
    lastPowerSampleLogMs_ = 0;
    WeAct03_ShowMessage("POWER", kColorCyan, "42V ENABLED", "RAMP + STABILIZE");
    logEvent("STEP4", "POWER_42V_EN ON");
    logEvent("STEP5", "HIGH-SIDE RAMP START");
  }

  /**
    * @brief  Program the ESP32-C3 from the firmware image stored on microSD.
    */
  void runFlashSequence()
  {
    // The preferred firmware file is /firmware.z (BZF1 + zlib stream). The raw
    // /firmware.bin path remains supported as a safe fallback and for diagnosis.
    // The ESP32-C3 ROM bootloader entry is handled by esp-serial-flasher through
    // the configured BOOT/EN GPIO callbacks before UART sync.
    state_ = AutoState::WaitRemove;
    lastFlashProgressPercent_ = 0;
    resetFlashDiagnostics();
    BenchSdResult statResult;
    uint32_t imageSize = 0;
    const char *selectedFirmwarePath = kCompressedFirmwarePath;

    statResult = sdCard_.statFile(kCompressedFirmwarePath, &imageSize);
    if (statResult != BenchSdResult::Ok)
    {
      selectedFirmwarePath = kFirmwarePath;
      statResult = sdCard_.statFile(kFirmwarePath, &imageSize);
    }

    if (statResult != BenchSdResult::Ok)
    {
      fail("E_SD", sdCard_.lastErrorText());
      return;
    }

    char binLine[32];
    snprintf(binLine,
             sizeof(binLine),
             "%s %lu B",
             selectedFirmwarePath == kCompressedFirmwarePath ? "Z" : "BIN",
             static_cast<unsigned long>(imageSize));
    WeAct03_ShowStatus("FLASH", kColorYellow, binLine, "CONNECT ESP...", 0);
    logEvent("BIN", binLine);

    // FatFs is configured without file locking. Detailed SD logs are suspended
    // only after the flasher announces that the firmware payload is about to open.
    flashSdDetailLogsSuspended_ = false;
    const EspProgramResult result = programmer_.programFirmwareFromSd(kFirmwarePath, kCompressedFirmwarePath);
    flashSdDetailLogsSuspended_ = false;
    flushFlashDiagnostics(result);
    if (result != EspProgramResult::Success)
    {
      fail(Esp32Programmer::resultToString(result), programmer_.lastErrorText());
      return;
    }

    WeAct03_ShowStatus("BOOT", kColorCyan, "FLASH OK", "RESET APP...", 100);
    if (!programmer_.resetIntoApplication())
    {
      fail("E_BOOT", "APP RESET FAIL");
      return;
    }

    state_ = AutoState::TestBms;
    stateSinceMs_ = millis();
    lastLoggedBmsResponses_ = bmsSimulator_.activity().successfulResponses;
    extProbeBytes_ = 0;
    // BUILD RADIOGRAPHIE : pas de verdict PASS possible, uniquement mesures.
    // 1) fronts electriques bruts sur PB15 (RO2) par interruption GPIO :
    //    aucun conflit USART, verdict binaire sur la presence de signal.
    // 2) capture du port PA3 a 115200 bauds pour identifier les 264 octets
    //    deterministes (boot-log ROM ESP32-C3 suspecte).
    bmsSimulator_.begin(nullptr);
    pinMode(BancPins::kExtDeRe, OUTPUT);
    digitalWrite(BancPins::kExtDeRe, LOW);
    gExtEdgeCount = 0;
    attachInterrupt(digitalPinToInterrupt(pinNametoDigitalPin(BancPins::kExtUartRx)), onExtEdge, CHANGE);
    gBmsSerial.begin(115200);
    slaveCaptureLength_ = 0;
    // L id device est affiche des maintenant : l operateur peut imprimer
    // l etiquette meme si le test fonctionnel echoue ensuite.
    char flashedIdText[16];
    if (programmer_.lastDeviceIdText(flashedIdText, sizeof(flashedIdText)))
    {
      WeAct03_ShowMessage("FLASHE OK", kColorGreen, flashedIdText, "TEST BMS...");
      logEvent("BMS", "START", flashedIdText);
    }
    else
    {
      WeAct03_ShowMessage("BMS", kColorCyan, "FLASH OK", "WAIT REQUEST");
      logEvent("BMS", "START", "WAIT 0x81..0x88");
    }
  }

  /**
    * @brief  Validate the battery-side RS485 path with the tapis firmware.
    */
  void handleBmsTest()
  {
    // Reference behavior from the tapis project:
    // BatteryService sends requests to 0x80 + battery_id and SlaveBridge
    // returns responses as 0x50 + battery_id. Here the bench plays the BMS:
    // it listens on RS485_BMS, decodes 0x81..0x88 requests and answers
    // 0x51..0x58 with Modbus CRC through BenchBmsSimulator.
    bmsSimulator_.update();
    // Capture brute du port PA3 a 115200 (identification du flux esclave).
    while (gBmsSerial.available() > 0)
    {
      const int raw = gBmsSerial.read();
      if (raw >= 0 && slaveCaptureLength_ < sizeof(slaveCapture_))
      {
        slaveCapture_[slaveCaptureLength_++] = static_cast<uint8_t>(raw);
      }
      extProbeBytes_++;
    }

    if (!measurements_.isCardPresent())
    {
      fail("E_CARD", "CARD REMOVED");
      return;
    }

    const BenchBmsActivity &activity = bmsSimulator_.activity();
    if (activity.successfulResponses != lastLoggedBmsResponses_)
    {
      char line1[48];
      char line2[48];
      snprintf(line1,
               sizeof(line1),
               "REQ 0x%02X -> RESP 0x%02X",
               activity.requestAddress,
               activity.responseAddress);
      snprintf(line2,
               sizeof(line2),
               "FUNC 0x%02X REG 0x%04X N=%u",
               activity.function,
               activity.startRegister,
               activity.registerCount);
      logEvent("BMS", line1, line2);
      lastLoggedBmsResponses_ = activity.successfulResponses;
    }

    if (bmsSimulator_.validFramesReceived() >= BancTests::kRequiredBmsResponses)
    {
      char line1[32];
      char line2[32];
      snprintf(line1, sizeof(line1), "REQ 0x%02X OK", activity.requestAddress);
      snprintf(line2, sizeof(line2), "RX #%lu (ecoute seule)", static_cast<unsigned long>(bmsSimulator_.validFramesReceived()));
      logEvent("BMS", "PASS", line2);
      delay(kPassDisplayMs);
      pass(line1, line2);
      return;
    }

    if ((millis() - stateSinceMs_) > BancTimeouts::kBmsFirstRequestTimeoutMs)
    {
      // Radiographie : consigne la capture esclave sur SD (hex + ASCII).
      for (size_t offset = 0; offset < slaveCaptureLength_; offset += 12)
      {
        char hexLine[32];
        char asciiLine[16];
        size_t at = 0;
        size_t ai = 0;
        for (size_t i = offset; i < slaveCaptureLength_ && i < offset + 12; ++i)
        {
          at += snprintf(hexLine + at, sizeof(hexLine) - at, "%02X", slaveCapture_[i]);
          asciiLine[ai++] = (slaveCapture_[i] >= 32 && slaveCapture_[i] < 127) ? static_cast<char>(slaveCapture_[i]) : '.';
        }
        asciiLine[ai] = 0;
        logEvent("SLVRAW", hexLine, asciiLine);
      }
      detachInterrupt(digitalPinToInterrupt(pinNametoDigitalPin(BancPins::kExtUartRx)));
      uint8_t rejected[8] = {0};
      const size_t rejectedCount = bmsSimulator_.lastRejectedFrame(rejected, sizeof(rejected));
      char diagText[40];
      if (rejectedCount > 0)
      {
        // Dump hex de la derniere trame rejetee : la cle du diagnostic.
        size_t at = 0;
        for (size_t i = 0; i < rejectedCount && at + 2 < sizeof(diagText); ++i)
        {
          at += snprintf(diagText + at, sizeof(diagText) - at, "%02X", rejected[i]);
        }
      }
      else
      {
        snprintf(diagText,
                 sizeof(diagText),
                 "EDG=%lu SLV=%lu",
                 static_cast<unsigned long>(gExtEdgeCount),
                 static_cast<unsigned long>(extProbeBytes_));
      }
      fail("E_BMS485", diagText);
      return;
    }

    char line1[32];
    char line2[32];
    if (!programmer_.lastDeviceIdText(line1, sizeof(line1)))
    {
      snprintf(line1, sizeof(line1), "WAIT 0x81..0x88");
    }
    snprintf(line2, sizeof(line2), "TEST BMS %lu/%u", static_cast<unsigned long>(bmsSimulator_.validFramesReceived()), BancTests::kRequiredBmsResponses);
    WeAct03_ShowMessage("BMS", kColorCyan, line1, line2);
  }

  /**
    * @brief  Keep the verdict visible until the board is removed.
    */
  void handleWaitRemove()
  {
    // Do not restart automatically while the same board is still inserted. This
    // makes PASS/FAIL readable and prevents repeated power cycling on one unit.
    if (measurements_.isCardPresent())
    {
      return;
    }

    power_.setTestPowerEnabled(false);
    state_ = AutoState::Idle;
    stateSinceMs_ = millis();
    showIdleScreen();
    logEvent("CARD", "REMOVED REARM");
  }

  /**
    * @brief  Display and log a passing verdict, then disable test power.
    * @param  line1 First operator-facing message line.
    * @param  line2 Second operator-facing message line.
    */
  void pass(const char *line1, const char *line2)
  {
    // Capture one final snapshot before cutting power so the PASS log contains
    // the measured rails that actually led to the verdict.
    const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
    logPowerSnapshot("PASS_SNAPSHOT", snapshot, millis() - stateSinceMs_, line1);
    // Board stays powered after PASS so the freshly flashed ESP32 can join
    // the workshop WiFi and show up in the MQTT UI (label printing flow).
    // Power is cut when the operator removes the board (handleWaitRemove).
    state_ = AutoState::WaitRemove;
    char deviceIdText[16];
    if (programmer_.lastDeviceIdText(deviceIdText, sizeof(deviceIdText)))
    {
      // Ecran final : l id exact vu dans l UI MQTT (= texte de l etiquette).
      WeAct03_ShowMessage("PASS", kColorGreen, deviceIdText, "ETIQUETTE PUIS RETIRER");
      logEvent("PASS", deviceIdText, line2);
    }
    else
    {
      WeAct03_ShowMessage("PASS", kColorGreen, line1, line2);
      logEvent("PASS", line1, line2);
    }
  }

  /**
    * @brief  Display and log a failing verdict, then disable test power.
    * @param  code Stable error code.
    * @param  detail Human-readable failure detail.
    */
  void fail(const char *code, const char *detail)
  {
    // Capture one final snapshot before power-off for post-mortem analysis.
    const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
    logPowerSnapshot("FAIL_SNAPSHOT", snapshot, millis() - stateSinceMs_, code);
    power_.setTestPowerEnabled(false);
    state_ = AutoState::WaitRemove;
    WeAct03_ShowMessage("FAIL", kColorRed, code, detail != nullptr ? detail : "");
    logEvent("FAIL", code, detail);
  }

  /**
    * @brief  Draw the idle screen.
    */
  void showIdleScreen()
  {
    WeAct03_ShowMessage("READY", kColorCyan, "POWER TEST MODE", "INSERT CARD");
  }

  /**
    * @brief  Toggle the user LED as a firmware heartbeat.
    */
  void updateHeartbeat()
  {
    // Fast visual proof that the STM32 firmware is still executing.
    if ((millis() - lastLedToggleMs_) < 300)
    {
      return;
    }

    lastLedToggleMs_ = millis();
    ledOn_ = !ledOn_;
    digitalWrite(BancPins::kUserLed, ledOn_ ? HIGH : LOW);
  }

  /**
    * @brief  Static adapter for ESP flash progress callback.
    */
  static void onFlashProgressThunk(uint8_t percent, void *context)
  {
    // C-style callback adapter required by Esp32Programmer.
    if (context == nullptr)
    {
      return;
    }

    static_cast<BenchAutoFlashApp *>(context)->onFlashProgress(percent);
  }

  /**
    * @brief  Static adapter for ESP flash status callback.
    */
  static void onFlashStatusThunk(const char *stage, const char *detail, void *context)
  {
    // C-style callback adapter required by Esp32Programmer.
    if (context == nullptr)
    {
      return;
    }

    static_cast<BenchAutoFlashApp *>(context)->onFlashStatus(stage, detail);
  }

  /**
    * @brief  Update the display with ESP flash progress.
    */
  void onFlashProgress(uint8_t percent)
  {
    // Keep the operator display focused on flash progress while detailed loader
    // stages are still persisted through onFlashStatus().
    lastFlashProgressPercent_ = percent;
    char line1[32];
    char line2[32];
    snprintf(line1, sizeof(line1), "WRITE %u%%", percent);
    snprintf(line2, sizeof(line2), "%s",
             percent >= 100 ? "VERIFY..." : "UART0 -> ESP32-C3");
    WeAct03_ShowStatus("FLASH", kColorYellow, line1, line2, percent);
  }

  /**
    * @brief  Log detailed ESP bootloader/flasher status.
    */
  void onFlashStatus(const char *stage, const char *detail)
  {
    // Loader stages are shown immediately because the flash routine is blocking
    // and the main loop cannot refresh the display while UART flashing runs.
    char buffer[96];
    char line1[32];
    char line2[32];
    snprintf(buffer,
             sizeof(buffer),
             "%s | %s",
             stage != nullptr ? stage : "",
             detail != nullptr ? detail : "");
    snprintf(line1, sizeof(line1), "%s", stage != nullptr ? stage : "FLASH");
    snprintf(line2, sizeof(line2), "%s", detail != nullptr ? detail : "");
    WeAct03_ShowStatus("FLASH", kColorYellow, line1, line2, lastFlashProgressPercent_);
    bufferFlashDiagnostic(stage, detail);
    if (!flashSdDetailLogsSuspended_)
    {
      logEvent("FLASHDBG", stage != nullptr ? stage : "", detail != nullptr ? detail : "");
    }
    if (stage != nullptr && detail != nullptr &&
        strcmp(stage, "FILE") == 0 && strcmp(detail, "open firmware") == 0)
    {
      logEvent("FLASH", "DETAIL SD LOGS SUSPENDED", "FIRMWARE FILE OPEN");
      flashSdDetailLogsSuspended_ = true;
    }
  }

  /**
    * @brief  Append one timestamped event to the bench text log.
    */
  void logEvent(const char *tag, const char *line1, const char *line2 = nullptr)
  {
    // All debug events are mirrored into bench_log.txt so the board can be
    // tested without keeping a live serial monitor connected.
    char buffer[160];
    if (line2 != nullptr && line2[0] != '\0')
    {
      snprintf(buffer,
               sizeof(buffer),
               "[%10lu] %s | %s | %s",
               static_cast<unsigned long>(millis()),
               tag != nullptr ? tag : "",
               line1 != nullptr ? line1 : "",
               line2);
    }
    else
    {
      snprintf(buffer,
               sizeof(buffer),
               "[%10lu] %s | %s",
               static_cast<unsigned long>(millis()),
               tag != nullptr ? tag : "",
               line1 != nullptr ? line1 : "");
    }
    const BenchSdResult logResult = sdCard_.appendLine(kLogPath, buffer);
    (void)logResult;
  }

  AutoState state_ = AutoState::Idle;
  unsigned long stateSinceMs_ = 0;
  unsigned long lastLedToggleMs_ = 0;
  unsigned long lastPowerSampleLogMs_ = 0;
  unsigned long lastForcePowerLogMs_ = 0;
  bool flashSdDetailLogsSuspended_ = false;
  uint8_t lastFlashProgressPercent_ = 0;
  char flashDiag_[kFlashDiagCapacity][96] = {};
  size_t flashDiagCount_ = 0;
  bool flashDiagOverflow_ = false;
  bool ledOn_ = false;
  uint16_t lastLoggedBmsResponses_ = 0;
  uint32_t extProbeBytes_ = 0;
  uint8_t slaveCapture_[96] = {0};
  size_t slaveCaptureLength_ = 0;

  BenchPowerControl power_;
  BenchMeasurements measurements_;
  BenchSdCard sdCard_;
  ModbusPort bmsPort_ = {};
  ModbusPort extSimPort_ = {};
  BenchBmsSimulator bmsSimulator_;
  Esp32Programmer programmer_;
};

BenchAutoFlashApp gApp;
} // namespace

/**
  * @brief  Arduino setup entry point.
  */
void setup()
{
  gApp.begin();
}

/**
  * @brief  Arduino main loop entry point.
  */
void loop()
{
  gApp.update();
}
