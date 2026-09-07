// Stub HardwareSerial pour les tests natifs : port serie muet.
// Les fonctions pures testees n'y touchent pas ; il permet juste la
// compilation des libs qui declarent un pointeur de port.
#ifndef HARDWARESERIAL_STUB_H
#define HARDWARESERIAL_STUB_H

#include <stddef.h>
#include <stdint.h>

class HardwareSerial
{
public:
  void begin(unsigned long) {}
  int available() { return 0; }
  int read() { return -1; }
  size_t write(const uint8_t *, size_t length) { return length; }
  void flush() {}
};

#endif
