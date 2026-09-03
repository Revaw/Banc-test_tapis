/**
  ******************************************************************************
  * @file    BenchBmsSimulator.h
  * @brief   Battery-side RS485 BMS simulator for bench validation.
  ******************************************************************************
  */

#ifndef BENCH_BMS_SIMULATOR_H
#define BENCH_BMS_SIMULATOR_H

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>

#include "ModbusLib.h"

/* Exported types ------------------------------------------------------------*/
/**
  * @brief  Last handled BMS-frame metadata for diagnostics.
  */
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

/**
  * @brief  Simulates the battery-side RS485 network expected by tapis firmware.
  *
  * Requests addressed as 0x81..0x88 are mapped to simulated batteries 1..8 and
  * answered with the 0x51..0x58 response convention used by the tapis project.
  */
class BenchBmsSimulator
{
public:
  /**
    * @brief  Attach a configured ModbusPort and reset simulator state.
    */
  void begin(ModbusPort *port);

  /**
    * @brief  Poll the RS485 port, decode complete frames and send responses.
    */
  void update();

  /**
    * @brief  Return the last observed frame/response activity.
    */
  const BenchBmsActivity &activity() const;

  /**
    * @brief  Check whether a successful exchange happened recently.
    */
  bool hasRecentSuccessfulExchange(unsigned long recentWindowMs) const;

  /**
    * @brief  Raw bytes received on the port since begin(), CRC-valid or not.
    */
  uint32_t totalBytesReceived() const { return totalRxBytes_; }

  /**
    * @brief  Listen-only mode: decode and count frames, never transmit.
    *         Required on the bench because the RS485 TX pins of the
    *         schematic have no USART TX function (see BancConfig.h).
    */
  void setListenOnly(bool listenOnly) { listenOnly_ = listenOnly; }

  /**
    * @brief  Frames received with a valid Modbus CRC since begin().
    */
  uint32_t validFramesReceived() const { return validFramesReceived_; }

  /**
    * @brief  Copy of the most recent buffered frame that failed the CRC
    *         check (diagnostic). Returns the number of bytes copied.
    */
  size_t lastRejectedFrame(uint8_t *out, size_t capacity) const;

  /**
    * @brief  First received bytes with their inter-byte spacing in ms
    *         (frame-assembly diagnostic). Returns bytes copied.
    */
  size_t firstBytes(uint8_t *bytes, uint16_t *deltasMs, size_t capacity) const;

private:
  /**
    * @brief  Minimal battery model exposed through Modbus holding registers.
    */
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

  /* Private functions -------------------------------------------------------*/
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

  /* Private variables -------------------------------------------------------*/
  ModbusPort *port_ = nullptr;
  SimulatedBattery batteries_[kMaxBatteries] = {};
  BenchBmsActivity activity_ = {};
  uint32_t totalRxBytes_ = 0;
  uint32_t validFramesReceived_ = 0;
  bool listenOnly_ = false;
  uint8_t lastRejected_[12] = {0};
  size_t lastRejectedLength_ = 0;
  uint8_t firstBytes_[32] = {0};
  uint16_t firstDeltasMs_[32] = {0};
  size_t firstCount_ = 0;
  unsigned long prevByteMs_ = 0;
  uint8_t rxBuffer_[kRxCapacity] = {0};
  size_t rxLength_ = 0;
  unsigned long lastByteMs_ = 0;
};

#endif
