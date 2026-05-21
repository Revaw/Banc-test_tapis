#ifndef RS485_PORT_H
#define RS485_PORT_H

#include <Arduino.h>
#include <HardwareSerial.h>

class Rs485Port
{
public:
  Rs485Port(HardwareSerial &serial, int deRePin, uint32_t baudRate);

  void begin();
  void setTransmitEnabled(bool enabled);
  size_t writeBytes(const uint8_t *data, size_t length);
  int available();
  int read();
  void flush();
  HardwareSerial &serial();

private:
  HardwareSerial &serial_;
  int deRePin_;
  uint32_t baudRate_;
};

#endif

