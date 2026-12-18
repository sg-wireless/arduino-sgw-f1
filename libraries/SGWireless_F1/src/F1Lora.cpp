#include "F1Lora.h"
#include "SGWireless_F1.h"

// SX1262 Opcodes
static constexpr uint8_t SX_CMD_SET_SLEEP              = 0x84;
static constexpr uint8_t SX_CMD_SET_STANDBY            = 0x80;
static constexpr uint8_t SX_CMD_SET_TX                 = 0x83;
static constexpr uint8_t SX_CMD_SET_RX                 = 0x82;
static constexpr uint8_t SX_CMD_SET_PACKET_TYPE        = 0x8A;
static constexpr uint8_t SX_CMD_SET_RF_FREQUENCY       = 0x86;
static constexpr uint8_t SX_CMD_SET_TX_PARAMS          = 0x8E;
static constexpr uint8_t SX_CMD_SET_PA_CONFIG          = 0x95;
static constexpr uint8_t SX_CMD_SET_REGULATOR_MODE     = 0x96;
static constexpr uint8_t SX_CMD_SET_DIO3_TCXO_CTRL     = 0x97;
static constexpr uint8_t SX_CMD_CALIBRATE_IMAGE        = 0x98;
static constexpr uint8_t SX_CMD_CALIBRATE              = 0x89;
static constexpr uint8_t SX_CMD_SET_DIO2_RF_SWITCH     = 0x9D;
static constexpr uint8_t SX_CMD_SET_BUFFER_BASE        = 0x8F;
static constexpr uint8_t SX_CMD_SET_MODULATION_PARAMS  = 0x8B;
static constexpr uint8_t SX_CMD_SET_PACKET_PARAMS      = 0x8C;
static constexpr uint8_t SX_CMD_SET_DIO_IRQ_PARAMS     = 0x08;
static constexpr uint8_t SX_CMD_GET_IRQ_STATUS         = 0x12;
static constexpr uint8_t SX_CMD_CLEAR_IRQ_STATUS       = 0x02;
static constexpr uint8_t SX_CMD_GET_RX_BUFFER_STATUS   = 0x13;
static constexpr uint8_t SX_CMD_GET_PACKET_STATUS      = 0x14;
static constexpr uint8_t SX_CMD_GET_STATUS             = 0xC0;
static constexpr uint8_t SX_CMD_WRITE_BUFFER           = 0x0E;
static constexpr uint8_t SX_CMD_READ_BUFFER            = 0x1E;

// IRQ Bit Masks
static constexpr uint16_t SX_IRQ_TX_DONE               = (1U << 0);
static constexpr uint16_t SX_IRQ_RX_DONE               = (1U << 1);
static constexpr uint16_t SX_IRQ_CRC_ERR               = (1U << 6);
static constexpr uint16_t SX_IRQ_TIMEOUT               = (1U << 9);
static constexpr uint16_t SX_IRQ_ALL                   = 0x03FF;

static const SPISettings SX_SPI_SETTINGS(8000000, MSBFIRST, SPI_MODE0);

bool F1Lora::waitNotBusy(uint32_t timeout_ms) {
  if (!_ioexp) return false;
  uint32_t t0 = millis();
  while (_ioexp->isLoraBusy()) {
    if (millis() - t0 > timeout_ms) return false;
    delay(1);
  }
  return true;
}

void F1Lora::writeCmd(uint8_t opcode, const uint8_t *params, uint8_t len) {
  waitNotBusy();
  SPI.beginTransaction(SX_SPI_SETTINGS);
  digitalWrite(F1_LORA_NSS, LOW);
  SPI.transfer(opcode);
  for (uint8_t i = 0; i < len; i++) {
    SPI.transfer(params[i]);
  }
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.endTransaction();
  if (opcode != SX_CMD_SET_SLEEP) {
    waitNotBusy();
  }
}

void F1Lora::readCmd(uint8_t opcode, uint8_t *out, uint8_t len) {
  waitNotBusy();
  SPI.beginTransaction(SX_SPI_SETTINGS);
  digitalWrite(F1_LORA_NSS, LOW);
  SPI.transfer(opcode);
  SPI.transfer(0x00); // NOP status byte
  for (uint8_t i = 0; i < len; i++) {
    out[i] = SPI.transfer(0x00);
  }
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.endTransaction();
}

void F1Lora::writeBuffer(uint8_t offset, const uint8_t *data, uint8_t len) {
  waitNotBusy();
  SPI.beginTransaction(SX_SPI_SETTINGS);
  digitalWrite(F1_LORA_NSS, LOW);
  SPI.transfer(SX_CMD_WRITE_BUFFER);
  SPI.transfer(offset);
  for (uint8_t i = 0; i < len; i++) {
    SPI.transfer(data[i]);
  }
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.endTransaction();
  waitNotBusy();
}

void F1Lora::readBuffer(uint8_t offset, uint8_t *data, uint8_t len) {
  waitNotBusy();
  SPI.beginTransaction(SX_SPI_SETTINGS);
  digitalWrite(F1_LORA_NSS, LOW);
  SPI.transfer(SX_CMD_READ_BUFFER);
  SPI.transfer(offset);
  SPI.transfer(0x00); // NOP
  for (uint8_t i = 0; i < len; i++) {
    data[i] = SPI.transfer(0x00);
  }
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.endTransaction();
}

uint8_t F1Lora::readStatus() {
  waitNotBusy();
  SPI.beginTransaction(SX_SPI_SETTINGS);
  digitalWrite(F1_LORA_NSS, LOW);
  uint8_t st = SPI.transfer(SX_CMD_GET_STATUS);
  SPI.transfer(0x00);
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.endTransaction();
  return st;
}

uint16_t F1Lora::getIrqStatus() {
  uint8_t buf[2] = {0, 0};
  readCmd(SX_CMD_GET_IRQ_STATUS, buf, 2);
  return (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
}

void F1Lora::clearIrqStatus(uint16_t mask) {
  uint8_t buf[2] = { (uint8_t)(mask >> 8), (uint8_t)(mask & 0xFF) };
  writeCmd(SX_CMD_CLEAR_IRQ_STATUS, buf, 2);
}

void F1Lora::setPacketParams(uint8_t payload_len) {
  // Preamble = 8 symbols, explicit header (0), payload_len, CRC ON (1), standard IQ (0)
  uint8_t p[6] = { 0x00, 0x08, 0x00, payload_len, 0x01, 0x00 };
  writeCmd(SX_CMD_SET_PACKET_PARAMS, p, 6);
}

bool F1Lora::begin(F1IOExpander &ioexp, uint32_t freq_hz, uint8_t sf, uint16_t bw_khz, int8_t tx_power_dbm) {
  _ioexp = &ioexp;
  _ready = false;
  _sf = constrain(sf, 5, 12);
  _bwKhz = bw_khz;

  // 1. Power up SX1262 & reset via PCAL6408A
  if (!_ioexp->setLoraPower(true)) return false;
  delay(20);
  _ioexp->resetLora(10);
  delay(20);

  pinMode(F1_LORA_NSS, OUTPUT);
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.begin(F1_LORA_SCK, F1_LORA_MISO, F1_LORA_MOSI, F1_LORA_NSS);

  if (!waitNotBusy(500)) return false;

  // 2. Standby RC
  uint8_t stdby = 0x00;
  writeCmd(SX_CMD_SET_STANDBY, &stdby, 1);

  // Check chip responds on SPI (valid status is never 0x00 or 0xFF)
  uint8_t st = readStatus();
  if (st == 0x00 || st == 0xFF) return false;

  // 3. F1 hardware RF config (verified against sg-sdk sx126x_stub.c & radio.c):
  //    - DC-DC regulator
  //    - DIO3 TCXO @ 1.7V (code 0x01), 5 ms timeout (320 * 15.625 us = 0x000140)
  //    - Full calibration + DIO2 RF switch enable
  uint8_t regMode = 0x01;
  writeCmd(SX_CMD_SET_REGULATOR_MODE, &regMode, 1);

  uint8_t tcxo[4] = { 0x01, 0x00, 0x01, 0x40 };
  writeCmd(SX_CMD_SET_DIO3_TCXO_CTRL, tcxo, 4);

  uint8_t calMask = 0x7F;
  writeCmd(SX_CMD_CALIBRATE, &calMask, 1);
  delay(10);

  uint8_t dio2En = 0x01;
  writeCmd(SX_CMD_SET_DIO2_RF_SWITCH, &dio2En, 1);

  // 4. Select LoRa packet engine (0x01)
  uint8_t pktType = 0x01;
  writeCmd(SX_CMD_SET_PACKET_TYPE, &pktType, 1);

  // 5. Set RF frequency: rfFreq = (freq_hz * 2^25) / 32e6
  uint32_t rfFreq = (uint32_t)(((uint64_t)freq_hz << 25) / 32000000ULL);
  uint8_t freqBuf[4] = {
    (uint8_t)(rfFreq >> 24), (uint8_t)(rfFreq >> 16),
    (uint8_t)(rfFreq >> 8),  (uint8_t)(rfFreq & 0xFF)
  };
  writeCmd(SX_CMD_SET_RF_FREQUENCY, freqBuf, 4);

  // Image calibration band for requested frequency
  uint8_t calImg[2] = { 0xE1, 0xE9 }; // 902-928 MHz default
  if (freq_hz < 500000000UL)      { calImg[0] = 0x6B; calImg[1] = 0x6F; } // 430-440
  else if (freq_hz < 800000000UL) { calImg[0] = 0x75; calImg[1] = 0x81; } // 470-510
  else if (freq_hz < 880000000UL) { calImg[0] = 0xD7; calImg[1] = 0xDB; } // 863-870
  writeCmd(SX_CMD_CALIBRATE_IMAGE, calImg, 2);

  // 6. SX1262 High-Power PA config (up to +22 dBm)
  int8_t pwr = constrain(tx_power_dbm, -9, 22);
  uint8_t paCfg[4] = { 0x04, 0x07, 0x00, 0x01 };
  writeCmd(SX_CMD_SET_PA_CONFIG, paCfg, 4);
  uint8_t txParams[2] = { (uint8_t)pwr, 0x04 }; // 200 us ramp
  writeCmd(SX_CMD_SET_TX_PARAMS, txParams, 2);

  // 7. Buffer base addresses = 0x00 / 0x00
  uint8_t baseAddr[2] = { 0x00, 0x00 };
  writeCmd(SX_CMD_SET_BUFFER_BASE, baseAddr, 2);

  // 8. Modulation params: SF, BW (0x04=125k, 0x05=250k, 0x06=500k), CR 4/5 (0x01), LDRO
  uint8_t bwCode = 0x04;
  if (bw_khz >= 500)      bwCode = 0x06;
  else if (bw_khz >= 250) bwCode = 0x05;
  uint8_t ldro = (_sf >= 11 && bwCode == 0x04) ? 0x01 : 0x00;
  uint8_t modParams[4] = { _sf, bwCode, 0x01, ldro };
  writeCmd(SX_CMD_SET_MODULATION_PARAMS, modParams, 4);

  setPacketParams(64);

  // 9. Route TX_DONE | RX_DONE | CRC_ERR | TIMEOUT to IRQ & DIO1
  uint16_t irqMask = SX_IRQ_TX_DONE | SX_IRQ_RX_DONE | SX_IRQ_CRC_ERR | SX_IRQ_TIMEOUT;
  uint8_t dioParams[8] = {
    (uint8_t)(irqMask >> 8), (uint8_t)(irqMask & 0xFF),
    (uint8_t)(irqMask >> 8), (uint8_t)(irqMask & 0xFF),
    0x00, 0x00, 0x00, 0x00
  };
  writeCmd(SX_CMD_SET_DIO_IRQ_PARAMS, dioParams, 8);
  clearIrqStatus(SX_IRQ_ALL);

  _ready = true;
  return true;
}

void F1Lora::end() {
  _ready = false;
  if (_ioexp) {
    _ioexp->setLoraPower(false);
  }
}

bool F1Lora::send(const uint8_t *data, uint8_t len, uint32_t timeout_ms) {
  if (!_ready || !data || len == 0) return false;

  uint8_t stdby = 0x00;
  writeCmd(SX_CMD_SET_STANDBY, &stdby, 1);
  clearIrqStatus(SX_IRQ_ALL);

  setPacketParams(len);
  writeBuffer(0x00, data, len);

  // Start TX with hardware timeout = 0 (we supervise timeout in software)
  uint8_t txTo[3] = { 0x00, 0x00, 0x00 };
  writeCmd(SX_CMD_SET_TX, txTo, 3);

  uint32_t t0 = millis();
  while (millis() - t0 < timeout_ms) {
    uint16_t irq = getIrqStatus();
    if (irq & SX_IRQ_TX_DONE) {
      clearIrqStatus(SX_IRQ_ALL);
      return true;
    }
    if (irq & SX_IRQ_TIMEOUT) {
      clearIrqStatus(SX_IRQ_ALL);
      return false;
    }
    delay(2);
  }
  writeCmd(SX_CMD_SET_STANDBY, &stdby, 1);
  clearIrqStatus(SX_IRQ_ALL);
  return false;
}

bool F1Lora::sendString(const String &msg, uint32_t timeout_ms) {
  uint8_t len = (uint8_t)min((size_t)255, msg.length());
  return send((const uint8_t *)msg.c_str(), len, timeout_ms);
}

int F1Lora::receive(uint8_t *buf, uint8_t max_len, uint32_t timeout_ms) {
  if (!_ready || !buf || max_len == 0) return 0;

  uint8_t stdby = 0x00;
  writeCmd(SX_CMD_SET_STANDBY, &stdby, 1);
  clearIrqStatus(SX_IRQ_ALL);
  setPacketParams(max_len);

  // Continuous RX (0xFFFFFF) supervised by software timeout
  uint8_t rxTo[3] = { 0xFF, 0xFF, 0xFF };
  writeCmd(SX_CMD_SET_RX, rxTo, 3);

  uint32_t t0 = millis();
  while (millis() - t0 < timeout_ms) {
    uint16_t irq = getIrqStatus();
    if (irq & SX_IRQ_RX_DONE) {
      clearIrqStatus(SX_IRQ_ALL);
      writeCmd(SX_CMD_SET_STANDBY, &stdby, 1);
      if (irq & SX_IRQ_CRC_ERR) {
        return 0;
      }
      uint8_t rxStat[2] = {0, 0};
      readCmd(SX_CMD_GET_RX_BUFFER_STATUS, rxStat, 2);
      uint8_t pktLen = min(rxStat[0], max_len);
      uint8_t startPtr = rxStat[1];
      readBuffer(startPtr, buf, pktLen);

      uint8_t pktStat[3] = {0, 0, 0};
      readCmd(SX_CMD_GET_PACKET_STATUS, pktStat, 3);
      _lastRssi = -(int16_t)(pktStat[0] / 2);
      _lastSnr  = ((int8_t)pktStat[1]) * 0.25f;
      return (int)pktLen;
    }
    delay(5);
  }

  writeCmd(SX_CMD_SET_STANDBY, &stdby, 1);
  clearIrqStatus(SX_IRQ_ALL);
  return 0;
}

bool F1Lora::receiveString(String &out, uint32_t timeout_ms) {
  uint8_t buf[256];
  int n = receive(buf, 255, timeout_ms);
  if (n <= 0) return false;
  buf[n] = '\0';
  out = String((const char *)buf);
  return true;
}
