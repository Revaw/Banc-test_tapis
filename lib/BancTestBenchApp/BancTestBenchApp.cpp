#include "BancTestBenchApp.h"

#include <ctype.h>

#include "BancConfig.h"
#include "BenchDisplay.h"
#include "BenchMeasurements.h"
#include "BenchPowerControl.h"
#include "BenchTypes.h"
#include "Esp32Programmer.h"
#include "ModbusLib.h"
#include "Rs485Port.h"

namespace
{
HardwareSerial gBmsSerial(BancPins::kBmsUartRx, BancPins::kBmsUartTx);
HardwareSerial gExtSerial(BancPins::kExtUartRx, BancPins::kExtUartTx);
HardwareSerial gEspSerial(BancPins::kEspUartRx, BancPins::kEspUartTx);

class BancTestBenchApp
{
public:
  BancTestBenchApp()
      : bmsPort_(gBmsSerial, BancPins::kBmsDeRe, BancSerial::kRs485BmsBaud),
        extPort_(gExtSerial, BancPins::kExtDeRe, BancSerial::kRs485ExtBaud),
        espProgrammer_(gEspSerial, BancPins::kEspBootDrive, BancPins::kEspResetDrive)
  {
  }

  void begin()
  {
    Serial.begin(BancSerial::kDebugBaud);
    delay(400);

    powerControl_.begin();
    measurements_.begin();
    display_.begin();
    bmsPort_.begin();
    extPort_.begin();
    espProgrammer_.begin();

    Serial.println();
    Serial.println("=== Banc test tapis chauffant ===");
    Serial.print("Projet: ");
    Serial.print(BancProject::kName);
    Serial.print(" v");
    Serial.println(BancProject::kVersion);
    Serial.println("Tapez 'help' pour les commandes.");

    setState(BenchState::Ready, BenchError::None, "Bench ready");
  }

  void update()
  {
    processConsole();
    runStateMachine();
    display_.update();
  }

private:
  void processConsole()
  {
    while (Serial.available() > 0)
    {
      const char raw = static_cast<char>(Serial.read());
      if (raw == '\r')
      {
        continue;
      }

      if (raw == '\n')
      {
        handleCommand(commandBuffer_);
        commandBuffer_ = "";
        continue;
      }

      if (isprint(static_cast<unsigned char>(raw)))
      {
        commandBuffer_ += raw;
      }
    }
  }

  void handleCommand(String command)
  {
    command.trim();
    command.toLowerCase();

    if (command.length() == 0)
    {
      return;
    }

    if (command == "help")
    {
      Serial.println("help, status, start, readrails, bootloader, sync, flash, reset_esp, power_on, power_off");
      return;
    }

    if (command == "status")
    {
      printStatus();
      return;
    }

    if (command == "start")
    {
      startSequence();
      return;
    }

    if (command == "readrails")
    {
      const BenchMeasurementsSnapshot snapshot = measurements_.readSnapshot();
      printSnapshot(snapshot);
      return;
    }

    if (command == "bootloader")
    {
      const bool ok = espProgrammer_.enterBootloader();
      Serial.println(ok ? "ESP bootloader requested." : "ESP bootloader request failed.");
      return;
    }

    if (command == "sync")
    {
      const bool ok = espProgrammer_.sync();
      Serial.println(ok ? "ESP sync OK." : "ESP sync failed.");
      return;
    }

    if (command == "flash")
    {
      executeFlashStep();
      return;
    }

    if (command == "reset_esp")
    {
      const bool ok = espProgrammer_.resetIntoApplication();
      Serial.println(ok ? "ESP application reset sent." : "ESP application reset failed.");
      return;
    }

    if (command == "power_on")
    {
      powerControl_.setTestPowerEnabled(true);
      Serial.println("42V test power enabled.");
      return;
    }

    if (command == "power_off")
    {
      powerControl_.setTestPowerEnabled(false);
      Serial.println("42V test power disabled.");
      return;
    }

    Serial.print("Commande inconnue: ");
    Serial.println(command);
  }

  void printStatus()
  {
    Serial.print("State=");
    Serial.print(benchStateToString(state_));
    Serial.print(" Error=");
    Serial.print(benchErrorToString(error_));
    Serial.print(" Power42V=");
    Serial.println(powerControl_.isTestPowerEnabled() ? "ON" : "OFF");

    printSnapshot(measurements_.readSnapshot());
  }

  void printSnapshot(const BenchMeasurementsSnapshot &snapshot)
  {
    Serial.print("Card=");
    Serial.print(snapshot.cardPresent ? "YES" : "NO");
    Serial.print(" 12V=");
    Serial.print(snapshot.rail12V, 2);
    Serial.print("V 3V3=");
    Serial.print(snapshot.rail3V3, 2);
    Serial.print("V Heater=");
    Serial.print(snapshot.heaterCurrentMa, 1);
    Serial.println("mA");
  }

  void startSequence()
  {
    if (state_ != BenchState::Ready && state_ != BenchState::Fail && state_ != BenchState::Pass)
    {
      Serial.println("Sequence deja en cours.");
      return;
    }

    setState(BenchState::CardDetect, BenchError::None, "Start requested");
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
        fail(BenchError::E_BMS485, "BMS485 KO");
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
    const EspProgramResult result = espProgrammer_.programFirmwareFromSd("/firmware/merged-flash.bin");

    switch (result)
    {
    case EspProgramResult::Success:
      setState(BenchState::BootFirmware, BenchError::None, "Flash OK");
      return;
    case EspProgramResult::SdUnavailable:
      fail(BenchError::E_SD, "microSD inactive");
      return;
    case EspProgramResult::StubNotIntegrated:
      fail(BenchError::E_FLASH, "Flasher a finaliser");
      return;
    case EspProgramResult::SyncFailed:
    case EspProgramResult::BootloaderEntryFailed:
    case EspProgramResult::IoError:
    default:
      fail(BenchError::E_FLASH, "Flash ESP KO");
      return;
    }
  }

  bool runBmsSmokeTest()
  {
    uint8_t frame[8];
    const int len = modbus_build_read_frame(frame, 1, REG_TOTAL_VOLTAGE, 1);
    if (len <= 0)
    {
      return false;
    }

    bmsPort_.writeBytes(frame, len);
    return true;
  }

  bool runExternal485SmokeTest()
  {
    uint8_t frame[8];
    const int len = modbus_build_standard_read_frame(frame, 0x01, 0x0000, 1);
    if (len <= 0)
    {
      return false;
    }

    extPort_.writeBytes(frame, len);
    return true;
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

    display_.setStatus(benchStateToString(newState), detail);
    Serial.print("[STATE] ");
    Serial.print(benchStateToString(newState));
    Serial.print(" | ");
    Serial.println(detail ? detail : "");
  }

  void fail(BenchError error, const char *detail)
  {
    powerControl_.setTestPowerEnabled(false);
    setState(BenchState::Fail, error, detail);
    Serial.print("[ERROR] ");
    Serial.println(benchErrorToString(error));
  }

  BenchState state_ = BenchState::Ready;
  BenchError error_ = BenchError::None;
  unsigned long stateSinceMs_ = 0;
  String commandBuffer_;

  BenchDisplay display_;
  BenchPowerControl powerControl_;
  BenchMeasurements measurements_;
  Rs485Port bmsPort_;
  Rs485Port extPort_;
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
