// Stub Arduino minimal pour les tests natifs (zone verte).
// Fournit juste assez de surface pour compiler les libs pures sur PC.
// N'existe QUE pour l'env de test [env:native] - jamais embarque.
#ifndef ARDUINO_STUB_H
#define ARDUINO_STUB_H

#include <stddef.h>
#include <stdint.h>
#include <string.h> // le vrai Arduino.h fournit memcpy & co transitivement

#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0

static inline void pinMode(int, int) {}
static inline void digitalWrite(int, int) {}
static inline void delay(unsigned long) {}

// Horloge factice : avance a chaque appel, suffisant pour les timeouts.
static inline unsigned long millis()
{
  static unsigned long fakeMs = 0;
  return fakeMs += 1;
}


// --- Surface STM32 (banc) : types et pins de BancConfig.h ---
typedef int PinName;
class Stream { public: size_t write(const unsigned char *, size_t l) { return l; } void flush() {} };
#define PA0 100
#define PA10 101
#define PA2 102
#define PA3 103
#define PA4 104
#define PA5 105
#define PA7 106
#define PA9 107
#define PA_10 108
#define PA_2 109
#define PA_3 110
#define PA_9 111
#define PB0 112
#define PB1 113
#define PB15 114
#define PC0 115
#define PC1 116
#define PC13 117
#define PC2_C 118
#define PC5 119
#define PC_10 120
#define PC_11 121
#define PC_12 122
#define PC_8 123
#define PC_9 124
#define PD4 125
#define PD8 126
#define PD9 127
#define PD_2 128
#define PD_8 129
#define PD_9 130
#define PE10 131
#define PE11 132
#define PE12 133
#define PE13 134
#define PE14 135
#define PE3 136
#define PE_12 137
#define PE_14 138

#endif
