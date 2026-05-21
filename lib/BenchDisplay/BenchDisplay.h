#ifndef BENCH_DISPLAY_H
#define BENCH_DISPLAY_H

#include <Arduino.h>

class BenchDisplay
{
public:
  void begin();
  void setStatus(const char *stateText, const char *detailText);
  void update();

private:
  String stateText_;
  String detailText_;
  bool dirty_ = false;
};

#endif

