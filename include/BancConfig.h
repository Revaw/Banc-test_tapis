#ifndef BANC_CONFIG_H
#define BANC_CONFIG_H

#include <Arduino.h>

namespace BancProject
{
static constexpr const char *kName = BENCH_PROJECT_NAME;
static constexpr const char *kVersion = BENCH_PROJECT_VERSION;
}

namespace BancOptions
{
// Simulation remains enabled for the first scaffold revision so the state
// machine can be exercised before all IO is wired on the bench.
static constexpr bool kEnableSimulation = true;
static constexpr bool kEnableSt7735 = false;
static constexpr bool kEnableSdCard = false;
static constexpr bool kEnableEspSerialFlasher = false;
}

namespace BancPins
{
static constexpr int kPower42VEnable = PB0;
static constexpr int kPower42VGood = PB1;

static constexpr int kEspBootDrive = PC13;
static constexpr int kEspResetDrive = PC14;

static constexpr int kPresencePgnd = PA0;
static constexpr int kMeasure12V = PA1;
static constexpr int kMeasure3V3 = PA2;
static constexpr int kMeasureHeaterCurrent = PA3;

static constexpr int kBmsDeRe = PB10;
static constexpr int kExtDeRe = PB11;

static constexpr int kDisplayCs = PA4;
static constexpr int kDisplayDc = PA5;
static constexpr int kDisplayRst = PA6;

static constexpr int kSdCs = PA15;
}

namespace BancLevels
{
// These levels drive bench-side transistors. Validate against the final
// hardware before first power-on.
static constexpr uint8_t kPower42VEnableActiveLevel = HIGH;
static constexpr uint8_t kEspBootAssertLevel = HIGH;
static constexpr uint8_t kEspResetAssertLevel = HIGH;
static constexpr uint8_t kRs485TransmitActiveLevel = HIGH;
}

namespace BancSerial
{
static constexpr unsigned long kDebugBaud = 115200;
static constexpr unsigned long kEspBootloaderBaud = 115200;
static constexpr unsigned long kRs485BmsBaud = 9600;
static constexpr unsigned long kRs485ExtBaud = 9600;
}

namespace BancTimeouts
{
static constexpr unsigned long kPowerRampMs = 1500;
static constexpr unsigned long kBootloaderResetLowMs = 60;
static constexpr unsigned long kBootloaderPostResetMs = 120;
static constexpr unsigned long kSyncTimeoutMs = 800;
static constexpr unsigned long kApplicationResetMs = 100;
static constexpr unsigned long kApplicationBootMs = 1200;
}

namespace BancThresholds
{
static constexpr float kRail12VMin = 10.8f;
static constexpr float kRail12VMax = 13.2f;
static constexpr float kRail3V3Min = 3.15f;
static constexpr float kRail3V3Max = 3.45f;
static constexpr float kHeaterCurrentOnMa = 100.0f;
static constexpr float kHeaterCurrentOffMaxMa = 10.0f;
}

namespace BancCalibration
{
// Example ADC scaling values. These must be adapted to the final resistor
// dividers on the real bench hardware.
static constexpr float kAdcReferenceVolts = 3.3f;
static constexpr float kAdcMaxCount = 4095.0f;
static constexpr float k12VDividerScale = 4.0f;
static constexpr float k3V3DividerScale = 1.0f;
static constexpr float kHeaterCurrentScaleMaPerVolt = 100.0f;
}

#endif

