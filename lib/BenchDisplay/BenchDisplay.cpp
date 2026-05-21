#include "BenchDisplay.h"

void BenchDisplay::begin()
{
  setStatus("READY", "Boot");
}

void BenchDisplay::setStatus(const char *stateText, const char *detailText)
{
  stateText_ = stateText ? stateText : "";
  detailText_ = detailText ? detailText : "";
  dirty_ = true;
}

void BenchDisplay::update()
{
  if (!dirty_)
  {
    return;
  }

  Serial.print("[DISPLAY] ");
  Serial.print(stateText_);
  if (detailText_.length() > 0)
  {
    Serial.print(" | ");
    Serial.print(detailText_);
  }
  Serial.println();

  dirty_ = false;
}
