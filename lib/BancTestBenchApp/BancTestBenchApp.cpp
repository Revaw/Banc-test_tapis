#include "BancTestBenchApp.h"

#include "BancConfig.h"
#include "BenchBmsSimulator.h"
#include "BenchDisplay.h"
#include "BenchMeasurements.h"
#include "BenchPowerControl.h"
#include "BenchSdCard.h"
#include "BenchTypes.h"
#include "Esp32Programmer.h"
#include "ModbusLib.h"

namespace
{
HardwareSerial gBmsSerial(BancPins::kBmsUartRx, BancPins::kBmsUartTx);
HardwareSerial gExtSerial(BancPins::kExtUartRx, BancPins::kExtUartTx);
HardwareSerial gEspSerial(BancPins::kEspUartRx, BancPins::kEspUartTx);

class BancTestBenchApp
{
public:
  BancTestBenchApp()
      : espProgrammer_(gEspSerial, BancPins::kEspBootDrive, BancPins::kEspResetDrive, sdCard_)
  {
    espProgrammer_.setProgressCallback(&BancTestBenchApp::onFlashProgressThunk, this);
    modbus_port_init(&bmsPort_, &gBmsSerial, BancPins::kBmsDeRe, BancSerial::kRs485BmsBaud);
    modbus_port_init(&extPort_, &gExtSerial, BancPins::kExtDeRe, BancSerial::kRs485ExtBaud);
  }

  void begin()
  {
    powerControl_.begin();
    measurements_.begin();
    display_.begin();
    sdCard_.begin();
    modbus_port_begin(&bmsPort_);
    modbus_port_begin(&extPort_);
    bmsSimulator_.begin(&bmsPort_);
    espProgrammer_.begin();

    setState(BenchState::Ready, BenchError::None, "Insert card");
  }

  void update()
  {
    bmsSimulator_.update();
    maybeAutoStartSequence();
    runStateMachine();
    display_.setMeasurements(measurements_.readSnapshot());
    display_.setBmsActivity(bmsSimulator_.activity());
    display_.update();
  }

private:
  void startSequence()
  {
    if (state_ != BenchState::Ready)
    {
      return;
    }

    setState(BenchState::CardDetect, BenchError::None, "Start requested");
  }

  void maybeAutoStartSequence()
  {
    const bool cardPresent = measurements_.readSnapshot().cardPresent;
    if (!cardPresent)
    {
      cardPreviouslyPresent_ = false;
      if (state_ == BenchState::Pass || state_ == BenchState::Fail)
      {
        error_ = BenchError::None;
        setState(BenchState::Ready, BenchError::None, "Insert card");
      }
      return;
    }

    if (!cardPreviouslyPresent_ && state_ == BenchState::Ready)
    {
      cardPreviouslyPresent_ = true;
      startSequence();
      return;
    }

    cardPreviouslyPresent_ = true;
  }

  void runStateMachine()
  {
    switch (state_)
    {
    case BenchState::Ready:
    case BenchState::Pass:
    case BenchState::Fail:
      return;

    case BenchState::CardDetect:
    {
      const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
      if (!snapshot.cardPresent)
      {
        fail(BenchError::E_CARD, "Carte absente");
        return;
      }
      setState(BenchState::PowerOn, BenchError::None, "Carte detectee");
      return;
    }

    case BenchState::PowerOn:
      powerControl_.setTestPowerEnabled(true);
      setState(BenchState::ValidateRails, BenchError::None, "42V ON");
      return;

    case BenchState::ValidateRails:
    {
      if (millis() - stateSinceMs_ < BancTimeouts::kPowerRampMs)
      {
        return;
      }

      const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
      if (snapshot.rail12V < BancThresholds::kRail12VMin || snapshot.rail12V > BancThresholds::kRail12VMax)
      {
        fail(BenchError::E_12V, "12V hors tolerance");
        return;
      }

      if (snapshot.rail3V3 < BancThresholds::kRail3V3Min || snapshot.rail3V3 > BancThresholds::kRail3V3Max)
      {
        fail(BenchError::E_3V3, "3V3 hors tolerance");
        return;
      }

      setState(BenchState::FlashEsp, BenchError::None, "Rails OK");
      return;
    }

    case BenchState::FlashEsp:
      executeFlashStep();
      return;

    case BenchState::BootFirmware:
      if (!espProgrammer_.resetIntoApplication())
      {
        fail(BenchError::E_BOOT, "Reset application KO");
        return;
      }
      setState(BenchState::TestBms485, BenchError::None, "Firmware boot");
      return;

    case BenchState::TestBms485:
      if (!runBmsSmokeTest())
      {
        if ((millis() - stateSinceMs_) > 3000)
        {
          fail(BenchError::E_BMS485, "BMS485 KO");
        }
        return;
      }
      setState(BenchState::TestExt485, BenchError::None, "BMS485 OK");
      return;

    case BenchState::TestExt485:
      if (!runExternal485SmokeTest())
      {
        fail(BenchError::E_EXT485, "EXT485 KO");
        return;
      }
      setState(BenchState::TestHeater, BenchError::None, "EXT485 OK");
      return;

    case BenchState::TestHeater:
      if (!runHeaterSmokeTest())
      {
        fail(BenchError::E_HEATER_ON, "HEATER KO");
        return;
      }
      setState(BenchState::Pass, BenchError::None, "Sequence complete");
      powerControl_.setTestPowerEnabled(false);
      return;
    }
  }

  void executeFlashStep()
  {
    display_.setStatus("FLASH", "CONNECT");
    display_.setFlashProgress(0);
    display_.update();

    const EspProgramResult result = espProgrammer_.programFirmwareFromSd("/firmware/merged-flash.bin");

    switch (result)
    {
    case EspProgramResult::Success:
      setState(BenchState::BootFirmware, BenchError::None, "Flash OK");
      return;
    case EspProgramResult::SdUnavailable:
      fail(BenchError::E_SD, "microSD inactive");
      return;
    case EspProgramResult::FirmwareMissing:
      fail(BenchError::E_SD, "BIN absent");
      return;
    case EspProgramResult::StubNotIntegrated:
      fail(BenchError::E_FLASH, "Flasher a finaliser");
      return;
    case EspProgramResult::FileOpenFailed:
    case EspProgramResult::FileReadFailed:
      fail(BenchError::E_SD, espProgrammer_.lastErrorText());
      return;
    case EspProgramResult::FlashStartFailed:
    case EspProgramResult::FlashWriteFailed:
    case EspProgramResult::FlashVerifyFailed:
    case EspProgramResult::SyncFailed:
    case EspProgramResult::BootloaderEntryFailed:
    case EspProgramResult::IoError:
    default:
      fail(BenchError::E_FLASH, espProgrammer_.lastErrorText());
      return;
    }
  }

  static void onFlashProgressThunk(uint8_t percent, void *context)
  {
    if (context == nullptr)
    {
      return;
    }

    static_cast<BancTestBenchApp *>(context)->onFlashProgress(percent);
  }

  void onFlashProgress(uint8_t percent)
  {
    char detail[20];
    snprintf(detail, sizeof(detail), "WRITE %u%%", percent);
    display_.setStatus("FLASH", detail);
    display_.setFlashProgress(percent);
    display_.update();
  }

  bool runBmsSmokeTest()
  {
    if (BancOptions::kEnableSimulation)
    {
      return true;
    }

    return bmsSimulator_.hasRecentSuccessfulExchange(2500);
  }

  bool runExternal485SmokeTest()
  {
    uint8_t frame[8];
    const int len = modbus_build_standard_read_frame(frame, 0x01, 0x0000, 1);
    if (len <= 0)
    {
      return false;
    }

    return modbus_port_write(&extPort_, frame, len) == static_cast<size_t>(len);
  }

  bool runHeaterSmokeTest()
  {
    const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
    return snapshot.heaterCurrentMa <= BancThresholds::kHeaterCurrentOffMaxMa;
  }

  void setState(BenchState newState, BenchError newError, const char *detail)
  {
    state_ = newState;
    error_ = newError;
    stateSinceMs_ = millis();
    if (newState != BenchState::FlashEsp)
    {
      display_.setFlashProgress(0);
    }

    display_.setStatus(benchStateToString(newState), detail);
  }

  void fail(BenchError error, const char *detail)
  {
    powerControl_.setTestPowerEnabled(false);
    setState(BenchState::Fail, error, detail);
  }

  BenchState state_ = BenchState::Ready;
  BenchError error_ = BenchError::None;
  unsigned long stateSinceMs_ = 0;
  bool cardPreviouslyPresent_ = false;

  BenchDisplay display_;
  BenchPowerControl powerControl_;
  BenchMeasurements measurements_;
  BenchSdCard sdCard_;
  BenchBmsSimulator bmsSimulator_;
  ModbusPort bmsPort_ = {};
  ModbusPort extPort_ = {};
  Esp32Programmer espProgrammer_;
};

BancTestBenchApp g_app;
} // namespace

void setupBancTestBenchApplication()
{
  g_app.begin();
}

void loopBancTestBenchApplication()
{
  g_app.update();
}
