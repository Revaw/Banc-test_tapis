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
// Global feature switches for the active auto bench application.
static constexpr bool kEnableSimulation = false;
static constexpr bool kEnableSt7735 = true;
static constexpr bool kEnableSdCard = true;
static constexpr bool kEnableEspSerialFlasher = true;
// Use the ESP32-C3 RAM flasher stub. This enables the fast programming path:
// higher UART rates, larger blocks, deflate writes and faster MD5/readback.
static constexpr bool kUseEspFlasherStub = true;
// Keep this false while validating the real power stage so the bench stops on
// bad rails instead of attempting to flash through a power fault.
static constexpr bool kBypassRailValidationForFlashTest = false;
// Enforces the requested 1->7 bring-up sequence:
// card detect, 42 V off, rails low check, enable 42 V, ramp, stabilize, cut on fault.
static constexpr bool kEnforcePowerRampSequence = true;
// Residual voltages can be present on the unpowered tapis board because of
// leakage, filters or signal backfeed. Keep the OFF-state precheck as a log-only
// diagnostic; the pass/fail decision is made on the powered 12 V and 3.3 V rails.
static constexpr bool kFailOnOffStateResidualRails = false;
// When the powered rails are valid, automatically program the ESP32-C3 from
// `/firmware.bin` stored at the root of the onboard microSD card.
static constexpr bool kEnableAutoFlashAfterPowerValidation = true;
// Diagnostic-only mode for hardware measurements with a multimeter.
// When true, the firmware keeps POWER_42V_EN asserted continuously and bypasses
// the normal automatic 1->7 safety sequence. Set back to false after measuring
// the 42 V nominal output and the tapis 12 V / 3.3 V rails.
static constexpr bool kForcePowerOnForMultimeter = false;
}

namespace BancPins
{
// Console debug:
// - `Serial` reste sur le port serie generique du variant WeAct
// - mapping variant: TX=PA9, RX=PA10

// Mapping confirme par le schema `SchematicProg`.
static constexpr PinName kEspUartTx = PA_9;
static constexpr PinName kEspUartRx = PA_10;
// PA4 (net RS485_DI du schema) n a AUCUNE fonction USART TX sur le H743 :
// le TX materiel de l USART2 est PA2 (libre et non cable). Le banc n emet
// jamais sur ce bus (ecoute seule), PA2 ne sert qu a initialiser l USART.
static constexpr PinName kBmsUartTx = PA_2;
// TX logiciel (bit-bang SoftwareSerial) sur le vrai net RS485_DI du schema :
// PA4 reste utilisable en GPIO, seule sa fonction USART manque.
static constexpr int kBmsSoftTx = PA4;
// Pin RX factice pour le constructeur SoftwareSerial (jamais en ecoute) :
// PD8 est libre depuis le re-mappage de la sonde EXT.
static constexpr int kBmsSoftTxDummyRx = PD8;
static constexpr PinName kBmsUartRx = PA_3;
// PD8 (RS485_DI2) est un TX USART3 alors que PB15 (RS485_RO2) est un RX
// USART1 : paire invalide. La sonde EXT ecoute en USART1 (PB15) avec un TX
// declare sur PB14 (libre, non cable, jamais utilise).
static constexpr PinName kExtUartTx = PB_14;
static constexpr PinName kExtUartRx = PB_15;

static constexpr int kPower42VEnable = PA0;
static constexpr int kPower42VGood = -1;

static constexpr int kEspBootDrive = PA7;
static constexpr int kEspResetDrive = PA5;

static constexpr int kPresencePgnd = PC5;
static constexpr int kMeasure12V = PC1;
static constexpr int kMeasure3V3 = PC2_C;
static constexpr int kMeasureHeaterCurrent = PC0;

static constexpr int kBmsDeRe = PB0;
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
static constexpr unsigned long kEspFlashBaud = 3000000;
static constexpr unsigned long kEspFallbackFlashBaud = 2000000;
static constexpr unsigned long kEspSafeFlashBaud = 1500000;
static constexpr unsigned long kEspLastResortFlashBaud = 460800;
static constexpr unsigned long kRs485BmsBaud = 9600;
static constexpr unsigned long kRs485ExtBaud = 9600;
}

namespace BancTimeouts
{
static constexpr unsigned long kPowerRampMs = 500;
static constexpr unsigned long kPowerPrecheckSettleMs = 250;
static constexpr unsigned long kBootloaderResetLowMs = 60;
static constexpr unsigned long kBootloaderPostResetMs = 120;
static constexpr unsigned long kSyncTimeoutMs = 800;
static constexpr unsigned long kApplicationResetMs = 100;
static constexpr unsigned long kApplicationBootMs = 300;
static constexpr unsigned long kBmsFirstRequestTimeoutMs = 15000;
}

namespace BancTests
{
// Phase RS485_BMS_SIM: the bench validates that the flashed tapis firmware
// sends at least one valid BMS request and receives the simulated Daly response.
static constexpr uint16_t kRequiredBmsResponses = 1;
}

namespace BancThresholds
{
// Electrical acceptance window requested for the bench power validation.
// The input path is named 42 V in the project, but the accepted measured range
// for the current hardware validation is 39 V to 41 V.
static constexpr float kInputSupplyMin = 39.0f;
static constexpr float kInputSupplyMax = 41.0f;
static constexpr float kRail12VMin = 11.6f;
static constexpr float kRail12VMax = 12.4f;
static constexpr float kRail3V3Min = 3.22f;
static constexpr float kRail3V3Max = 3.35f;
static constexpr float kRail12VOffMax = 0.6f;
static constexpr float kRail3V3OffMax = 0.25f;
static constexpr float kHeaterCurrentOnMa = 100.0f;
static constexpr float kHeaterCurrentOffMaxMa = 10.0f;
}

namespace BancCalibration
{
// ADC scaling derived from the current bench schematic:
// - MESURE_12V: R60 || R59 = 50k high side, R62 = 10k low side, R63 is only
//   a series filter resistor for the ADC input, so scale = (50k + 10k) / 10k.
// - MESURE_3V3: R57 = 10k high side and R58 = 10k low side, so the ADC sees
//   half of the real 3.3 V rail and the reconstructed rail scale is 2.
static constexpr float kAdcReferenceVolts = 3.3f;
static constexpr float kAdcMaxCount = 4095.0f;
static constexpr float k12VDividerScale = 6.0f;
static constexpr float k3V3DividerScale = 2.0f;
static constexpr float kHeaterCurrentScaleMaPerVolt = 100.0f;
}

#endif
