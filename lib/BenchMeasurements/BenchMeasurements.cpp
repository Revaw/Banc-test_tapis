#include "BenchMeasurements.h"

#include "BancConfig.h"

void BenchMeasurements::begin()
{
  pinMode(BancPins::kPresencePgnd, INPUT_PULLUP);
  pinMode(BancPins::kMeasure12V, INPUT_ANALOG);
  pinMode(BancPins::kMeasure3V3, INPUT_ANALOG);
  pinMode(BancPins::kMeasureHeaterCurrent, INPUT_ANALOG);
}

BenchMeasurementsSnapshot BenchMeasurements::readSnapshot() const
{
  BenchMeasurementsSnapshot snapshot;
  snapshot.cardPresent = isCardPresent();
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

float BenchMeasurements::readVoltageFromAdcPin(int pin, float scale) const
{
  const float raw = static_cast<float>(analogRead(pin));
  const float volts = (raw / BancCalibration::kAdcMaxCount) * BancCalibration::kAdcReferenceVolts;
  return volts * scale;
}

