#ifndef BENCH_BMS_SIMULATOR_H
#define BENCH_BMS_SIMULATOR_H

#include <Arduino.h>

#include "ModbusLib.h"

struct BenchBmsActivity
{
  bool frameReceived = false;
  bool frameHandled = false;
  bool responseSent = false;
  uint8_t requestAddress = 0;
  uint8_t responseAddress = 0;
  uint8_t function = 0;
  uint8_t batteryId = 0;
  uint16_t startRegister = 0;
  uint16_t registerCount = 0;
  uint16_t successfulResponses = 0;
  unsigned long lastActivityMs = 0;
};

class BenchBmsSimulator
{
public:
  void begin(ModbusPort *port);
  void update();
  const BenchBmsActivity &activity() const;
  bool hasRecentSuccessfulExchange(unsigned long recentWindowMs) const;

private:
  struct SimulatedBattery
  {
    uint8_t batteryId = 1;
    uint16_t totalVoltageDeciV = 520;
    int16_t currentDeciA = -18;
    uint16_t socDeciPercent = 865;
    uint16_t heartbeat = 1;
    uint16_t cellCount = 13;
    uint16_t maxCellVoltageMv = 4025;
    uint16_t minCellVoltageMv = 3988;
    uint16_t maxCellTempC = 23;
    uint16_t minCellTempC = 21;
    bool chargeMosfetEnabled = true;
    bool dischargeMosfetEnabled = true;
    uint16_t wakeSource = 1;
    uint16_t faultWords[9] = {0};
    uint32_t ratedCapacityMah = 20000;
    uint32_t actualCapacityMah = 18750;
  };

  static constexpr size_t kMaxBatteries = 8;
  static constexpr size_t kRxCapacity = 64;

  bool processBufferedFrame();
  bool buildReadResponse(uint8_t requestAddress,
                         uint16_t startRegister,
                         uint16_t registerCount,
                         uint8_t *response,
                         size_t responseCapacity,
                         size_t *responseLength);
  bool buildWriteSingleResponse(uint8_t requestAddress,
                                uint16_t regAddress,
                                uint16_t value,
                                uint8_t *response,
                                size_t responseCapacity,
                                size_t *responseLength);
  bool buildExceptionResponse(uint8_t requestAddress,
                              uint8_t function,
                              uint8_t exceptionCode,
                              uint8_t *response,
                              size_t responseCapacity,
                              size_t *responseLength);
  bool readRegisterValue(uint8_t batteryId, uint16_t regAddress, uint16_t *value) const;
  uint8_t requestToBatteryId(uint8_t requestAddress) const;
  uint8_t responseAddressForRequest(uint8_t requestAddress) const;
  SimulatedBattery *batteryById(uint8_t batteryId);
  const SimulatedBattery *batteryById(uint8_t batteryId) const;
  void initializeBatteries();

  ModbusPort *port_ = nullptr;
  SimulatedBattery batteries_[kMaxBatteries] = {};
  BenchBmsActivity activity_ = {};
  uint8_t rxBuffer_[kRxCapacity] = {0};
  size_t rxLength_ = 0;
  unsigned long lastByteMs_ = 0;
};

#endif
