#include "BenchBmsSimulator.h"

namespace
{
constexpr uint8_t kFunctionReadHolding = 0x03;
constexpr uint8_t kFunctionWriteSingle = 0x06;
constexpr uint8_t kExceptionIllegalFunction = 0x01;
constexpr uint8_t kExceptionIllegalDataAddress = 0x02;
constexpr unsigned long kInterFrameGapMs = 6;
}

void BenchBmsSimulator::begin(ModbusPort *port)
{
  port_ = port;
  rxLength_ = 0;
  lastByteMs_ = 0;
  firstCount_ = 0;
  prevByteMs_ = 0;
  totalRxBytes_ = 0;
  validFramesReceived_ = 0;
  activity_ = {};
  initializeBatteries();
}

void BenchBmsSimulator::update()
{
  if (port_ == nullptr)
  {
    return;
  }

  while (modbus_port_available(port_) > 0)
  {
    const int raw = modbus_port_read(port_);
    if (raw < 0)
    {
      break;
    }

    if (rxLength_ < sizeof(rxBuffer_))
    {
      rxBuffer_[rxLength_++] = static_cast<uint8_t>(raw);
    }
    else
    {
      rxLength_ = 0;
    }

    totalRxBytes_++;
    const unsigned long nowMs = millis();
    if (firstCount_ < (sizeof(firstBytes_) / sizeof(firstBytes_[0])))
    {
      firstBytes_[firstCount_] = static_cast<uint8_t>(raw);
      const unsigned long delta = (prevByteMs_ == 0) ? 0 : (nowMs - prevByteMs_);
      firstDeltasMs_[firstCount_] = delta > 65535UL ? 65535U : static_cast<uint16_t>(delta);
      firstCount_++;
    }
    prevByteMs_ = nowMs;
    lastByteMs_ = nowMs;
  }

  // Decoupage par CRC glissant : les requetes Modbus du tapis font toujours
  // 8 octets, et la boucle principale peut etre PLUS LENTE que la cadence
  // des trames (l ecran est redessine a chaque passage, ~500 ms) : un
  // critere de silence inter-trame n est donc jamais satisfait au moment du
  // test. Le CRC fait foi, sans aucune dependance au timing.
  while (rxLength_ >= 8)
  {
    if (modbus_frame_has_valid_crc(rxBuffer_, 8))
    {
      const size_t remaining = rxLength_;
      rxLength_ = 8;
      processBufferedFrame();
      rxLength_ = remaining - 8;
      memmove(rxBuffer_, rxBuffer_ + 8, rxLength_);
    }
    else
    {
      // Resynchronisation octet par octet ; on garde une trace du motif
      // rejete pour le diagnostic.
      lastRejectedLength_ = 8;
      memcpy(lastRejected_, rxBuffer_, 8);
      rxLength_ -= 1;
      memmove(rxBuffer_, rxBuffer_ + 1, rxLength_);
    }
  }
}

size_t BenchBmsSimulator::firstBytes(uint8_t *bytes, uint16_t *deltasMs, size_t capacity) const
{
  const size_t count = firstCount_ < capacity ? firstCount_ : capacity;
  memcpy(bytes, firstBytes_, count);
  memcpy(deltasMs, firstDeltasMs_, count * sizeof(uint16_t));
  return count;
}

size_t BenchBmsSimulator::lastRejectedFrame(uint8_t *out, size_t capacity) const
{
  const size_t count = lastRejectedLength_ < capacity ? lastRejectedLength_ : capacity;
  memcpy(out, lastRejected_, count);
  return count;
}

const BenchBmsActivity &BenchBmsSimulator::activity() const
{
  return activity_;
}

bool BenchBmsSimulator::hasRecentSuccessfulExchange(unsigned long recentWindowMs) const
{
  return activity_.responseSent &&
         activity_.successfulResponses > 0 &&
         (millis() - activity_.lastActivityMs) <= recentWindowMs;
}

bool BenchBmsSimulator::processBufferedFrame()
{
  activity_.frameReceived = false;
  activity_.frameHandled = false;
  activity_.responseSent = false;

  if (!modbus_frame_has_valid_crc(rxBuffer_, rxLength_))
  {
    lastRejectedLength_ = rxLength_ < sizeof(lastRejected_) ? rxLength_ : sizeof(lastRejected_);
    memcpy(lastRejected_, rxBuffer_, lastRejectedLength_);
    return false;
  }

  validFramesReceived_++;

  const uint8_t requestAddress = rxBuffer_[0];
  const uint8_t function = rxBuffer_[1];
  const uint16_t startRegister = static_cast<uint16_t>(rxBuffer_[2] << 8) | rxBuffer_[3];
  const uint16_t registerCount = static_cast<uint16_t>(rxBuffer_[4] << 8) | rxBuffer_[5];

  activity_.frameReceived = true;
  activity_.requestAddress = requestAddress;
  activity_.responseAddress = responseAddressForRequest(requestAddress);
  activity_.function = function;
  activity_.batteryId = requestToBatteryId(requestAddress);
  activity_.startRegister = startRegister;
  activity_.registerCount = registerCount;
  activity_.lastActivityMs = millis();

  uint8_t response[96] = {0};
  size_t responseLength = 0;
  bool responseReady = false;

  if (function == kFunctionReadHolding)
  {
    responseReady = buildReadResponse(requestAddress,
                                      startRegister,
                                      registerCount,
                                      response,
                                      sizeof(response),
                                      &responseLength);
    if (!responseReady)
    {
      responseReady = buildExceptionResponse(requestAddress,
                                             function,
                                             kExceptionIllegalDataAddress,
                                             response,
                                             sizeof(response),
                                             &responseLength);
    }
  }
  else if (function == kFunctionWriteSingle)
  {
    responseReady = buildWriteSingleResponse(requestAddress,
                                             startRegister,
                                             registerCount,
                                             response,
                                             sizeof(response),
                                             &responseLength);
    if (!responseReady)
    {
      responseReady = buildExceptionResponse(requestAddress,
                                             function,
                                             kExceptionIllegalDataAddress,
                                             response,
                                             sizeof(response),
                                             &responseLength);
    }
  }
  else
  {
    responseReady = buildExceptionResponse(requestAddress,
                                           function,
                                           kExceptionIllegalFunction,
                                           response,
                                           sizeof(response),
                                           &responseLength);
  }

  activity_.frameHandled = responseReady;
  if (listenOnly_)
  {
    // Aucune emission : le DE/RE reste en reception, le bus n est jamais
    // pilote par le banc. La reception seule suffit au verdict du test.
    return responseReady;
  }
  if (!responseReady || responseLength == 0)
  {
    return false;
  }

  activity_.responseSent = modbus_port_write(port_, response, responseLength) == responseLength;
  if (activity_.responseSent)
  {
    activity_.successfulResponses++;
  }

  return activity_.responseSent;
}

bool BenchBmsSimulator::buildReadResponse(uint8_t requestAddress,
                                          uint16_t startRegister,
                                          uint16_t registerCount,
                                          uint8_t *response,
                                          size_t responseCapacity,
                                          size_t *responseLength)
{
  if (registerCount == 0 || registerCount > 32)
  {
    return false;
  }

  const size_t payloadBytes = static_cast<size_t>(registerCount) * 2;
  const size_t totalLength = 3 + payloadBytes + 2;
  if (response == nullptr || responseLength == nullptr || totalLength > responseCapacity)
  {
    return false;
  }

  const uint8_t batteryId = requestToBatteryId(requestAddress);
  response[0] = responseAddressForRequest(requestAddress);
  response[1] = kFunctionReadHolding;
  response[2] = static_cast<uint8_t>(payloadBytes);

  for (uint16_t offset = 0; offset < registerCount; ++offset)
  {
    uint16_t registerValue = 0;
    if (!readRegisterValue(batteryId, static_cast<uint16_t>(startRegister + offset), &registerValue))
    {
      return false;
    }

    response[3 + offset * 2] = static_cast<uint8_t>((registerValue >> 8) & 0xFF);
    response[4 + offset * 2] = static_cast<uint8_t>(registerValue & 0xFF);
  }

  const uint16_t crc = calculateCRC16(response, totalLength - 2);
  response[totalLength - 2] = static_cast<uint8_t>(crc & 0xFF);
  response[totalLength - 1] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  *responseLength = totalLength;
  return true;
}

bool BenchBmsSimulator::buildWriteSingleResponse(uint8_t requestAddress,
                                                 uint16_t regAddress,
                                                 uint16_t value,
                                                 uint8_t *response,
                                                 size_t responseCapacity,
                                                 size_t *responseLength)
{
  if (response == nullptr || responseLength == nullptr || responseCapacity < 8)
  {
    return false;
  }

  SimulatedBattery *battery = batteryById(requestToBatteryId(requestAddress));
  if (battery == nullptr)
  {
    return false;
  }

  if (regAddress == 0x0100U)
  {
    battery->batteryId = static_cast<uint8_t>(value & 0x00FF);
  }
  else
  {
    return false;
  }

  response[0] = responseAddressForRequest(requestAddress);
  response[1] = kFunctionWriteSingle;
  response[2] = static_cast<uint8_t>((regAddress >> 8) & 0xFF);
  response[3] = static_cast<uint8_t>(regAddress & 0xFF);
  response[4] = static_cast<uint8_t>((value >> 8) & 0xFF);
  response[5] = static_cast<uint8_t>(value & 0xFF);

  const uint16_t crc = calculateCRC16(response, 6);
  response[6] = static_cast<uint8_t>(crc & 0xFF);
  response[7] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  *responseLength = 8;
  return true;
}

bool BenchBmsSimulator::buildExceptionResponse(uint8_t requestAddress,
                                               uint8_t function,
                                               uint8_t exceptionCode,
                                               uint8_t *response,
                                               size_t responseCapacity,
                                               size_t *responseLength)
{
  if (response == nullptr || responseLength == nullptr || responseCapacity < 5)
  {
    return false;
  }

  response[0] = responseAddressForRequest(requestAddress);
  response[1] = static_cast<uint8_t>(function | 0x80);
  response[2] = exceptionCode;
  const uint16_t crc = calculateCRC16(response, 3);
  response[3] = static_cast<uint8_t>(crc & 0xFF);
  response[4] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  *responseLength = 5;
  return true;
}

bool BenchBmsSimulator::readRegisterValue(uint8_t batteryId, uint16_t regAddress, uint16_t *value) const
{
  if (value == nullptr)
  {
    return false;
  }

  const SimulatedBattery *battery = batteryById(batteryId);
  if (battery == nullptr)
  {
    return false;
  }

  switch (regAddress)
  {
  case 0x0038:
    *value = battery->totalVoltageDeciV;
    return true;
  case 0x0039:
    *value = static_cast<uint16_t>(30000 + battery->currentDeciA);
    return true;
  case 0x003A:
    *value = battery->socDeciPercent;
    return true;
  case 0x003B:
    *value = battery->heartbeat;
    return true;
  case 0x003C:
    *value = battery->cellCount;
    return true;
  case 0x003D:
    *value = 0;
    return true;
  case 0x003E:
    *value = battery->maxCellVoltageMv;
    return true;
  case 0x003F:
    *value = 0;
    return true;
  case 0x0040:
    *value = battery->minCellVoltageMv;
    return true;
  case 0x0041:
    *value = 0;
    return true;
  case 0x0042:
    *value = static_cast<uint16_t>(battery->maxCellVoltageMv - battery->minCellVoltageMv);
    return true;
  case 0x0043:
    *value = static_cast<uint16_t>(battery->maxCellTempC + 40);
    return true;
  case 0x0044:
    *value = 0;
    return true;
  case 0x0045:
    *value = static_cast<uint16_t>(battery->minCellTempC + 40);
    return true;
  case 0x0052:
    *value = battery->chargeMosfetEnabled ? 1U : 0U;
    return true;
  case 0x0053:
    *value = battery->dischargeMosfetEnabled ? 1U : 0U;
    return true;
  case 0x006B:
    *value = battery->wakeSource;
    return true;
  case 0x006C:
    *value = 0;
    return true;
  case 0x006D:
  case 0x006E:
  case 0x006F:
  case 0x0070:
  case 0x0071:
  case 0x0072:
  case 0x0073:
    *value = battery->faultWords[regAddress - 0x006B];
    return true;
  case 0x0100:
    *value = battery->batteryId;
    return true;
  case 0x0109:
    *value = static_cast<uint16_t>((battery->ratedCapacityMah >> 16) & 0xFFFF);
    return true;
  case 0x010A:
    *value = static_cast<uint16_t>(battery->ratedCapacityMah & 0xFFFF);
    return true;
  case 0x010B:
    *value = static_cast<uint16_t>((battery->actualCapacityMah >> 16) & 0xFFFF);
    return true;
  case 0x010C:
    *value = static_cast<uint16_t>(battery->actualCapacityMah & 0xFFFF);
    return true;
  case 0x0145:
  case 0x014A:
  case 0x014E:
  case 0x0152:
  case 0x0156:
    *value = 0;
    return true;
  default:
    return false;
  }
}

uint8_t BenchBmsSimulator::requestToBatteryId(uint8_t requestAddress) const
{
  if (requestAddress >= 0x81 && requestAddress <= 0x88)
  {
    return static_cast<uint8_t>(requestAddress - 0x80);
  }

  return 1;
}

uint8_t BenchBmsSimulator::responseAddressForRequest(uint8_t requestAddress) const
{
  if (requestAddress == 0x81)
  {
    return 0x51;
  }

  if (requestAddress >= 0x81 && requestAddress <= 0x88)
  {
    return static_cast<uint8_t>(requestAddress - 0x30);
  }

  return 0x51;
}

BenchBmsSimulator::SimulatedBattery *BenchBmsSimulator::batteryById(uint8_t batteryId)
{
  if (batteryId == 0 || batteryId > kMaxBatteries)
  {
    return nullptr;
  }

  return &batteries_[batteryId - 1];
}

const BenchBmsSimulator::SimulatedBattery *BenchBmsSimulator::batteryById(uint8_t batteryId) const
{
  if (batteryId == 0 || batteryId > kMaxBatteries)
  {
    return nullptr;
  }

  return &batteries_[batteryId - 1];
}

void BenchBmsSimulator::initializeBatteries()
{
  for (size_t index = 0; index < kMaxBatteries; ++index)
  {
    SimulatedBattery &battery = batteries_[index];
    battery = SimulatedBattery{};
    battery.batteryId = static_cast<uint8_t>(index + 1);
    battery.totalVoltageDeciV = static_cast<uint16_t>(514 + index * 2);
    battery.currentDeciA = static_cast<int16_t>(-12 - index);
    battery.socDeciPercent = static_cast<uint16_t>(845 - index * 5);
    battery.heartbeat = static_cast<uint16_t>(10 + index);
    battery.maxCellVoltageMv = static_cast<uint16_t>(4010 + index * 2);
    battery.minCellVoltageMv = static_cast<uint16_t>(3980 + index * 2);
    battery.maxCellTempC = static_cast<uint16_t>(22 + index);
    battery.minCellTempC = static_cast<uint16_t>(19 + index);
    battery.wakeSource = 1;
  }
}
