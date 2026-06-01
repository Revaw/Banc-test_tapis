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
static constexpr bool kEnableSt7735 = true;
static constexpr bool kEnableSdCard = true;
static constexpr bool kEnableEspSerialFlasher = true;
}

namespace BancPins
{
// Console debug:
// - `Serial` reste sur le port serie generique du variant WeAct
// - mapping variant: TX=PA9, RX=PA10

// Mapping confirme par le schema `SchematicProg`.
static constexpr PinName kEspUartTx = PA_9;
static constexpr PinName kEspUartRx = PA_10;
static constexpr PinName kBmsUartTx = PA_4;
static constexpr PinName kBmsUartRx = PA_3;
static constexpr PinName kExtUartTx = PD_8;
static constexpr PinName kExtUartRx = PB_15;

static constexpr int kPower42VEnable = PA5;
static constexpr int kPower42VGood = -1;

static constexpr int kEspBootDrive = PA7;
static constexpr int kEspResetDrive = PA2;

static constexpr int kPresencePgnd = PC5;
static constexpr int kMeasure12V = PC1;
static constexpr int kMeasure3V3 = PC4;
static constexpr int kMeasureHeaterCurrent = PC_2;

static constexpr int kBmsDeRe = PB2;
static constexpr int kExtDeRe = PB1;

// Ecran ST7735 onboard:
// - SPI4 SCK = PE12
// - SPI4 MOSI = PE14
// - SPI4 CS = PE11
// - DC = PE13
// - BL = PE10
// - pas de ligne reset dediee documentee
static constexpr int kDisplayCs = PE11;
static constexpr int kDisplayDc = PE13;
static constexpr int kDisplayRst = -1;
static constexpr int kDisplayBacklight = PE10;
static constexpr PinName kDisplaySpiSck = PE_12;
static constexpr PinName kDisplaySpiMosi = PE_14;

// microSD onboard en SDMMC1 4-bit, pas en SPI/CS.
static constexpr int kSdDetect = PD4;
static constexpr PinName kSdCmd = PD_2;
static constexpr PinName kSdCk = PC_12;
static constexpr PinName kSdD0 = PC_8;
static constexpr PinName kSdD1 = PC_9;
static constexpr PinName kSdD2 = PC_10;
static constexpr PinName kSdD3 = PC_11;

static constexpr int kUserLed = PE3;
static constexpr int kUserButton = PC13;
}

namespace BancLevels
{
// These levels drive bench-side transistors. Validate against the final
// hardware before first power-on.
static constexpr uint8_t kPower42VEnableActiveLevel = HIGH;
static constexpr uint8_t kEspBootAssertLevel = HIGH;
static constexpr uint8_t kEspResetAssertLevel = HIGH;
static constexpr uint8_t kRs485TransmitActiveLevel = HIGH;
// Le repo WeAct mentionne `PD4` cote microSD, mais la polarite de detect n'est
// pas confirmee par la spec du banc. On ne bloque donc pas le montage SD dessus.
static constexpr bool kUseSdDetectSignal = false;
static constexpr uint8_t kSdDetectPresentLevel = LOW;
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
