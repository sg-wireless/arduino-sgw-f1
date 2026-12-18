#include "SGWireless_F1.h"
#include <WiFi.h>
#include <PPP.h>

// PCAL6408A Register Map
static constexpr uint8_t PCAL6408A_REG_INPUT    = 0x00;
static constexpr uint8_t PCAL6408A_REG_OUTPUT   = 0x01;
static constexpr uint8_t PCAL6408A_REG_POLARITY = 0x02;
static constexpr uint8_t PCAL6408A_REG_CONFIG   = 0x03; // 1 = input, 0 = output

// BQ27421 Standard Command Map
static constexpr uint8_t BQ27421_CMD_TEMP     = 0x02; // 0.1 K
static constexpr uint8_t BQ27421_CMD_VOLTAGE  = 0x04; // mV
static constexpr uint8_t BQ27421_CMD_AVG_CURR = 0x10; // mA (signed)
static constexpr uint8_t BQ27421_CMD_SOC      = 0x1C; // %

SGWirelessF1 F1;

// ── F1Led ─────────────────────────────────────────────────────────────────────

void F1Led::begin(uint8_t pin) {
  _pin = pin;
  off();
}

void F1Led::setColor(uint8_t r, uint8_t g, uint8_t b) {
  rgbLedWrite(_pin, r, g, b);
}

void F1Led::setHex(uint32_t rgb) {
  uint8_t r = (rgb >> 16) & 0xFF;
  uint8_t g = (rgb >> 8) & 0xFF;
  uint8_t b = rgb & 0xFF;
  setColor(r, g, b);
}

void F1Led::off() {
  setColor(0, 0, 0);
}

// ── F1IOExpander (PCAL6408A @ 0x21) ───────────────────────────────────────────

bool F1IOExpander::begin(TwoWire &bus, uint8_t addr) {
  _bus = &bus;
  _addr = addr;
  _outState = 0x00;
  if (!isPresent()) return false;
  // Clear polarity inversion (ensures raw SX1262 BUSY active-high on P6)
  writeReg(PCAL6408A_REG_POLARITY, 0x00);
  // P0..P4 = outputs (0), P5..P7 = inputs (1) -> 0b11100000 = 0xE0
  if (!writeReg(PCAL6408A_REG_OUTPUT, _outState)) return false;
  return writeReg(PCAL6408A_REG_CONFIG, 0xE0);
}

bool F1IOExpander::isPresent() {
  _bus->beginTransmission(_addr);
  return _bus->endTransmission() == 0;
}

bool F1IOExpander::writeReg(uint8_t reg, uint8_t val) {
  _bus->beginTransmission(_addr);
  _bus->write(reg);
  _bus->write(val);
  return _bus->endTransmission() == 0;
}

bool F1IOExpander::readReg(uint8_t reg, uint8_t &val) {
  _bus->beginTransmission(_addr);
  _bus->write(reg);
  if (_bus->endTransmission(false) != 0) return false;
  if (_bus->requestFrom(_addr, (uint8_t)1) != 1) return false;
  val = _bus->read();
  return true;
}

bool F1IOExpander::setLoraPower(bool enable) {
  if (enable) {
    _outState |= (F1_IOEXP_LORA_POWER | F1_IOEXP_LORA_RESET_N);
  } else {
    _outState &= ~(F1_IOEXP_LORA_POWER | F1_IOEXP_LORA_RESET_N);
  }
  return writeReg(PCAL6408A_REG_OUTPUT, _outState);
}

bool F1IOExpander::resetLora(uint16_t pulse_ms) {
  _outState &= ~F1_IOEXP_LORA_RESET_N;
  if (!writeReg(PCAL6408A_REG_OUTPUT, _outState)) return false;
  delay(pulse_ms);
  _outState |= F1_IOEXP_LORA_RESET_N;
  return writeReg(PCAL6408A_REG_OUTPUT, _outState);
}

bool F1IOExpander::setLtePower(bool enable) {
  if (enable) {
    _outState |= (F1_IOEXP_LTE_POWER | F1_IOEXP_LTE_RESET_N);
  } else {
    _outState &= ~(F1_IOEXP_LTE_POWER | F1_IOEXP_LTE_RESET_N);
  }
  return writeReg(PCAL6408A_REG_OUTPUT, _outState);
}

bool F1IOExpander::resetLte(uint16_t pulse_ms) {
  _outState &= ~F1_IOEXP_LTE_RESET_N;
  if (!writeReg(PCAL6408A_REG_OUTPUT, _outState)) return false;
  delay(pulse_ms);
  _outState |= F1_IOEXP_LTE_RESET_N;
  return writeReg(PCAL6408A_REG_OUTPUT, _outState);
}

bool F1IOExpander::setSecureElementPower(bool enable) {
  if (enable) _outState |= F1_IOEXP_SECURE_EN;
  else        _outState &= ~F1_IOEXP_SECURE_EN;
  return writeReg(PCAL6408A_REG_OUTPUT, _outState);
}

bool F1IOExpander::readInputs(uint8_t &val) {
  return readReg(PCAL6408A_REG_INPUT, val);
}

bool F1IOExpander::isLoraInterrupt() {
  uint8_t v = 0;
  return readInputs(v) && ((v & F1_IOEXP_LORA_INT) != 0);
}

bool F1IOExpander::isLoraBusy() {
  uint8_t v = 0;
  return readInputs(v) && ((v & F1_IOEXP_LORA_BUSY) != 0);
}

bool F1IOExpander::isLteRing() {
  uint8_t v = 0;
  return readInputs(v) && ((v & F1_IOEXP_LTE_RING) != 0);
}

// ── F1Battery (BQ27421 @ 0x55) ────────────────────────────────────────────────

bool F1Battery::begin(TwoWire &bus, uint8_t addr) {
  _bus = &bus;
  _addr = addr;
  return isPresent();
}

bool F1Battery::isPresent() {
  _bus->beginTransmission(_addr);
  return _bus->endTransmission() == 0;
}

bool F1Battery::readWord(uint8_t cmd, uint16_t &out) {
  _bus->beginTransmission(_addr);
  _bus->write(cmd);
  if (_bus->endTransmission(false) != 0) return false;
  if (_bus->requestFrom(_addr, (uint8_t)2) != 2) return false;
  uint8_t lo = _bus->read();
  uint8_t hi = _bus->read();
  out = (uint16_t)(lo | ((uint16_t)hi << 8));
  return true;
}

bool F1Battery::readVoltage(uint16_t &mv) {
  return readWord(BQ27421_CMD_VOLTAGE, mv);
}

bool F1Battery::readPercent(uint16_t &soc) {
  return readWord(BQ27421_CMD_SOC, soc);
}

bool F1Battery::readCurrent(int16_t &ma) {
  uint16_t raw = 0;
  if (!readWord(BQ27421_CMD_AVG_CURR, raw)) return false;
  ma = (int16_t)raw;
  return true;
}

bool F1Battery::readTemperatureC(float &temp_c) {
  uint16_t raw = 0;
  if (!readWord(BQ27421_CMD_TEMP, raw)) return false;
  temp_c = (raw * 0.1f) - 273.15f;
  return true;
}

uint16_t F1Battery::voltage_mV() {
  uint16_t mv = 0;
  return readVoltage(mv) ? mv : 0;
}

uint16_t F1Battery::percent() {
  uint16_t soc = 0;
  return readPercent(soc) ? soc : 0;
}

// ── F1LteModem (UART1 TX=47, RX=48) ───────────────────────────────────────────

bool F1LteModem::begin(F1IOExpander &ioexp, uint32_t baud) {
  _ioexp = &ioexp;
  if (!_ioexp->setLtePower(true)) return false;
  delay(200);
  Serial1.begin(baud, SERIAL_8N1, F1_LTE_RX, F1_LTE_TX);
  _started = true;
  return true;
}

void F1LteModem::end() {
  if (_pppConnected) {
    disconnectPPP();
    return;
  }
  if (_started) {
    Serial1.end();
    _started = false;
  }
  if (_ioexp) {
    _ioexp->setLtePower(false);
  }
}

bool F1LteModem::connectPPP(F1IOExpander &ioexp, const char *apn,
                            const char *sim_pin, uint32_t timeout_ms) {
  _ioexp = &ioexp;
  _pppConnected = false;

  if (_started) {
    Serial1.end();
    _started = false;
  }

  // Power on Sequans Monarch LTE-M modem via PCAL6408A (P1/P3)
  if (!_ioexp->setLtePower(true)) return false;
  delay(2500);

#if CONFIG_LWIP_PPP_SUPPORT && defined(ARDUINO_HAS_ESP_MODEM)
  PPP.setApn(apn);
  if (sim_pin && sim_pin[0] != '\0') {
    PPP.setPin(sim_pin);
  }
  // F1 LTE UART1: TX=47, RX=48, RTS=33, CTS=6 @ 115200 factory baud
  PPP.setPins(F1_LTE_TX, F1_LTE_RX, F1_LTE_RTS, F1_LTE_CTS,
              ESP_MODEM_FLOW_CONTROL_HW);

  if (!PPP.begin(PPP_MODEM_GENERIC, 1, 115200)) {
    return false;
  }

  uint32_t t0 = millis();
  while (!PPP.attached()) {
    if (millis() - t0 > timeout_ms) {
      PPP.end();
      return false;
    }
    delay(500);
  }

  // Switch modem from AT command mode into LWIP PPP cellular data mode
  if (!PPP.mode(ESP_MODEM_MODE_DATA)) {
    PPP.end();
    return false;
  }

  uint32_t remain = (millis() - t0 < timeout_ms) ? (timeout_ms - (millis() - t0)) : 5000;
  if (!PPP.waitStatusBits(ESP_NETIF_CONNECTED_BIT, remain)) {
    PPP.end();
    return false;
  }

  _pppConnected = true;
  return true;
#else
  (void)apn; (void)sim_pin; (void)timeout_ms;
  return false;
#endif
}

void F1LteModem::disconnectPPP() {
#if CONFIG_LWIP_PPP_SUPPORT && defined(ARDUINO_HAS_ESP_MODEM)
  PPP.end();
#endif
  _pppConnected = false;
  if (_ioexp) {
    _ioexp->setLtePower(false);
  }
}

IPAddress F1LteModem::localIP() const {
#if CONFIG_LWIP_PPP_SUPPORT && defined(ARDUINO_HAS_ESP_MODEM)
  return PPP.localIP();
#else
  return IPAddress(0, 0, 0, 0);
#endif
}

int F1LteModem::rssi() const {
#if CONFIG_LWIP_PPP_SUPPORT && defined(ARDUINO_HAS_ESP_MODEM)
  return PPP.RSSI();
#else
  return 99;
#endif
}

String F1LteModem::imei() const {
#if CONFIG_LWIP_PPP_SUPPORT && defined(ARDUINO_HAS_ESP_MODEM)
  return PPP.IMEI();
#else
  return "";
#endif
}

String F1LteModem::operatorName() const {
#if CONFIG_LWIP_PPP_SUPPORT && defined(ARDUINO_HAS_ESP_MODEM)
  return PPP.operatorName();
#else
  return "";
#endif
}

String F1LteModem::sendAT(const String &cmd, uint32_t timeout_ms) {
  if (!_started) return "";
  while (Serial1.available()) Serial1.read();
  Serial1.print(cmd);
  Serial1.print("\r\n");

  String resp;
  uint32_t t0 = millis();
  while (millis() - t0 < timeout_ms) {
    while (Serial1.available()) {
      resp += (char)Serial1.read();
    }
    if (resp.indexOf("OK") >= 0 || resp.indexOf("ERROR") >= 0) {
      break;
    }
    delay(5);
  }
  return resp;
}

// ── SGWirelessF1 Facade ───────────────────────────────────────────────────────

bool SGWirelessF1::begin(uint32_t serial_baud, bool init_user_i2c) {
  if (serial_baud > 0) {
    Serial.begin(serial_baud);
    delay(300);
  }

  led.begin(F1_RGB_LED_PIN);

  // Internal I2C0: PCAL6408A IO Expander (0x21)
  Wire.begin(F1_I2C0_SDA, F1_I2C0_SCL, 400000);
  bool io_ok = ioexp.begin(Wire, F1_IOEXP_ADDR);

  // Board / User I2C1 (SDA=15, SCL=16): BQ27421 Fuel Gauge (0x55) + external sensors
  if (init_user_i2c) {
    Wire1.begin(F1_USER_SDA, F1_USER_SCL, 400000);
    battery.begin(Wire1, F1_FUELGAUGE_ADDR);
  }
  return io_ok;
}

bool SGWirelessF1::beginLoraSPI() {
  if (!ioexp.setLoraPower(true)) return false;
  delay(20);
  ioexp.resetLora(20);
  pinMode(F1_LORA_NSS, OUTPUT);
  digitalWrite(F1_LORA_NSS, HIGH);
  SPI.begin(F1_LORA_SCK, F1_LORA_MISO, F1_LORA_MOSI, F1_LORA_NSS);
  return true;
}

void SGWirelessF1::printSystemInfo(Stream &out) {
  out.println("\n================================================");
  out.println("   SG Wireless F1 Starter Kit (SGW3501 / S3)    ");
  out.println("================================================");
  out.printf("Chip:         %s (rev %d @ %d MHz)\n",
             ESP.getChipModel(), ESP.getChipRevision(), ESP.getCpuFreqMHz());
  out.printf("Flash Size:   %.2f MB\n", ESP.getFlashChipSize() / (1024.0 * 1024.0));
  out.printf("PSRAM Size:   %.2f MB (Free: %.2f MB)\n",
             ESP.getPsramSize() / (1024.0 * 1024.0),
             ESP.getFreePsram() / (1024.0 * 1024.0));
  out.printf("Wi-Fi MAC:    %s\n", WiFi.macAddress().c_str());
  out.printf("PCAL6408A:    %s (0x%02X on I2C0 SDA=%d SCL=%d)\n",
             ioexp.isPresent() ? "OK" : "NOT FOUND",
             F1_IOEXP_ADDR, F1_I2C0_SDA, F1_I2C0_SCL);

  if (battery.isPresent()) {
    uint16_t mv = 0, soc = 0;
    float tc = 0.0f;
    battery.readVoltage(mv);
    battery.readPercent(soc);
    battery.readTemperatureC(tc);
    out.printf("BQ27421 Batt: %u mV | %u%% | %.1f C\n", mv, soc, tc);
  } else {
    out.println("BQ27421 Batt: NOT FOUND");
  }
  out.println("================================================\n");
}
