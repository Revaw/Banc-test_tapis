#include "BenchMeasurements.h"

#include "BancConfig.h"

void BenchMeasurements::begin()
{
  // Presence is detected by the PGND return path; the voltage channels are
  // sampled as analog inputs after the external divider / RC networks.
  // The calibration constants use a 12-bit ADC range, so force Arduino's ADC
  // resolution before any raw sample is converted into engineering units.
  analogReadResolution(12);

  pinMode(BancPins::kPresencePgnd, INPUT_PULLUP);
  pinMode(BancPins::kMeasure12V, INPUT_ANALOG);
  pinMode(BancPins::kMeasure3V3, INPUT_ANALOG);
  pinMode(BancPins::kMeasureHeaterCurrent, INPUT_ANALOG);
}

BenchMeasurementsSnapshot BenchMeasurements::readSnapshot() const
{
  // The snapshot carries both reconstructed engineering values and raw ADC
  // counts so the log can prove whether a fault is analog or calibration-related.
  BenchMeasurementsSnapshot snapshot;
  snapshot.cardPresent = isCardPresent();
  snapshot.raw12VAdc = readRail12VRaw();
  snapshot.raw3V3Adc = readRail3V3Raw();
  snapshot.rawHeaterAdc = readHeaterCurrentRaw();
  snapshot.rail12V = readRail12V();
  snapshot.rail3V3 = readRail3V3();
  snapshot.heaterCurrentMa = readHeaterCurrentMa();
  return snapshot;
}

bool BenchMeasurements::isCardPresent() const
{
  if (BancOptions::kEnableSimulation)
  {
    return true;
  }

  return digitalRead(BancPins::kPresencePgnd) == LOW;
}

float BenchMeasurements::readRail12V() const
{
  if (BancOptions::kEnableSimulation)
  {
    return 12.05f;
  }

  return readVoltageFromAdcPin(BancPins::kMeasure12V, BancCalibration::k12VDividerScale);
}

float BenchMeasurements::readRail3V3() const
{
  if (BancOptions::kEnableSimulation)
  {
    return 3.31f;
  }

  return readVoltageFromAdcPin(BancPins::kMeasure3V3, BancCalibration::k3V3DividerScale);
}

float BenchMeasurements::readHeaterCurrentMa() const
{
  if (BancOptions::kEnableSimulation)
  {
    return 0.0f;
  }

  const float volts = readVoltageFromAdcPin(BancPins::kMeasureHeaterCurrent, 1.0f);
  return volts * BancCalibration::kHeaterCurrentScaleMaPerVolt;
}

uint16_t BenchMeasurements::readRail12VRaw() const
{
  if (BancOptions::kEnableSimulation)
  {
    return static_cast<uint16_t>((12.05f / BancCalibration::k12VDividerScale) *
                                 BancCalibration::kAdcMaxCount /
                                 BancCalibration::kAdcReferenceVolts);
  }

  return readRawAdcPin(BancPins::kMeasure12V);
}

uint16_t BenchMeasurements::readRail3V3Raw() const
{
  if (BancOptions::kEnableSimulation)
  {
    return static_cast<uint16_t>((3.31f / BancCalibration::k3V3DividerScale) *
                                 BancCalibration::kAdcMaxCount /
                                 BancCalibration::kAdcReferenceVolts);
  }

  return readRawAdcPin(BancPins::kMeasure3V3);
}

uint16_t BenchMeasurements::readHeaterCurrentRaw() const
{
  if (BancOptions::kEnableSimulation)
  {
    return 0;
  }

  return readRawAdcPin(BancPins::kMeasureHeaterCurrent);
}

uint16_t BenchMeasurements::readRawAdcPin(int pin) const
{
  return static_cast<uint16_t>(analogRead(pin));
}

float BenchMeasurements::readVoltageFromAdcPin(int pin, float scale) const
{
  // ADC counts are converted with Vref then rescaled back to the real rail
  // using the divider factor extracted from the schematic.
  const float raw = static_cast<float>(readRawAdcPin(pin));
  const float volts = (raw / BancCalibration::kAdcMaxCount) * BancCalibration::kAdcReferenceVolts;
  return volts * scale;
}
