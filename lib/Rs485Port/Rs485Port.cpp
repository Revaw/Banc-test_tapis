#include "Rs485Port.h"

#include "BancConfig.h"

Rs485Port::Rs485Port(HardwareSerial &serial, int deRePin, uint32_t baudRate)
    : serial_(serial), deRePin_(deRePin), baudRate_(baudRate)
{
}

void Rs485Port::begin()
{
  pinMode(deRePin_, OUTPUT);
  setTransmitEnabled(false);
  serial_.begin(baudRate_);
}

void Rs485Port::setTransmitEnabled(bool enabled)
{
  digitalWrite(deRePin_, enabled ? BancLevels::kRs485TransmitActiveLevel
                                 : !BancLevels::kRs485TransmitActiveLevel);
}

size_t Rs485Port::writeBytes(const uint8_t *data, size_t length)
{
  setTransmitEnabled(true);
  const size_t written = serial_.write(data, length);
  serial_.flush();
  setTransmitEnabled(false);
  return written;
}

int Rs485Port::available()
{
  return serial_.available();
}

int Rs485Port::read()
{
  return serial_.read();
}

void Rs485Port::flush()
{
  serial_.flush();
}

HardwareSerial &Rs485Port::serial()
{
  return serial_;
}

