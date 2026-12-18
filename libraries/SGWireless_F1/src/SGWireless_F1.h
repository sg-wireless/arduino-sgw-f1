/*
 * SGWireless_F1.h — Official Arduino Library for SG Wireless F1 (SGW3501 / ESP32-S3)
 *
 * Verified hardware mapping from sg-sdk (SGW3501-F1-StarterKit):
 *   - RGB LED (WS2812B):    GPIO 21
 *   - Internal I2C0:        SDA = GPIO 8, SCL = GPIO 7, INT = GPIO 9 (400 kHz)
 *       * PCAL6408A IOExp:  0x21 (P0=LoRa_PWR, P1=LTE_PWR, P2=LoRa_RST_N, P3=LTE_RST_N,
 *                                 P4=SECURE_EN, P5=LoRa_DIO1, P6=LoRa_BUSY, P7=LTE_RING)
 *   - Board / User I2C1:    SDA = GPIO 15, SCL = GPIO 16 (400 kHz)
 *       * BQ27421 Gauge:    0x55 (Battery Voltage, SoC %, Current, Temperature)
 *       * External sensors: e.g., MPU6050 (0x68)
 *   - LoRa SX1262 (SPI):    NSS = 34, MOSI = 35, SCK = 36, MISO = 37
 *   - LTE-M Modem (UART1):  TX = 47, RX = 48, RTS = 33, CTS = 6
 */

#ifndef SGWIRELESS_F1_H
#define SGWIRELESS_F1_H

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <IPAddress.h>
#include "F1Lora.h"

// Hardware pin defaults (can also come from variants/sgw3501_f1_starterkit/pins_arduino.h)
#ifndef F1_RGB_LED_PIN
  #define F1_RGB_LED_PIN     21
#endif
#ifndef F1_I2C0_SCL
  #define F1_I2C0_SCL        7
#endif
#ifndef F1_I2C0_SDA
  #define F1_I2C0_SDA        8
#endif
#ifndef F1_IOEXP_INT
  #define F1_IOEXP_INT       9
#endif
#ifndef F1_IOEXP_ADDR
  #define F1_IOEXP_ADDR      0x21
#endif
#ifndef F1_FUELGAUGE_ADDR
  #define F1_FUELGAUGE_ADDR  0x55
#endif
#ifndef F1_USER_SDA
  #define F1_USER_SDA        15
#endif
#ifndef F1_USER_SCL
  #define F1_USER_SCL        16
#endif
#ifndef F1_LORA_NSS
  #define F1_LORA_NSS        34
#endif
#ifndef F1_LORA_MOSI
  #define F1_LORA_MOSI       35
#endif
#ifndef F1_LORA_SCK
  #define F1_LORA_SCK        36
#endif
#ifndef F1_LORA_MISO
  #define F1_LORA_MISO       37
#endif
#ifndef F1_LTE_TX
  #define F1_LTE_TX          47
#endif
#ifndef F1_LTE_RX
  #define F1_LTE_RX          48
#endif
#ifndef F1_LTE_RTS
  #define F1_LTE_RTS         33
#endif
#ifndef F1_LTE_CTS
  #define F1_LTE_CTS         6
#endif

// PCAL6408A Bit Masks
#define F1_IOEXP_LORA_POWER    (1U << 0)  // P0 (output)
#define F1_IOEXP_LTE_POWER     (1U << 1)  // P1 (output)
#define F1_IOEXP_LORA_RESET_N  (1U << 2)  // P2 (output, active low)
#define F1_IOEXP_LTE_RESET_N   (1U << 3)  // P3 (output, active low)
#define F1_IOEXP_SECURE_EN     (1U << 4)  // P4 (output)
#define F1_IOEXP_LORA_INT      (1U << 5)  // P5 (input: SX1262 DIO1)
#define F1_IOEXP_LORA_BUSY     (1U << 6)  // P6 (input: SX1262 BUSY)
#define F1_IOEXP_LTE_RING      (1U << 7)  // P7 (input: LTE RING)

class F1Led {
public:
  void begin(uint8_t pin = F1_RGB_LED_PIN);
  void setColor(uint8_t r, uint8_t g, uint8_t b);
  void setHex(uint32_t rgb);
  void off();

private:
  uint8_t _pin = F1_RGB_LED_PIN;
};

class F1IOExpander {
public:
  bool begin(TwoWire &bus = Wire, uint8_t addr = F1_IOEXP_ADDR);
  bool isPresent();

  bool setLoraPower(bool enable);
  bool resetLora(uint16_t pulse_ms = 20);

  bool setLtePower(bool enable);
  bool resetLte(uint16_t pulse_ms = 100);

  bool setSecureElementPower(bool enable);

  bool isLoraInterrupt();
  bool isLoraBusy();
  bool isLteRing();
  bool readInputs(uint8_t &val);

private:
  TwoWire *_bus = &Wire;
  uint8_t _addr = F1_IOEXP_ADDR;
  uint8_t _outState = 0x00;

  bool writeReg(uint8_t reg, uint8_t val);
  bool readReg(uint8_t reg, uint8_t &val);
};

class F1Battery {
public:
  bool begin(TwoWire &bus = Wire, uint8_t addr = F1_FUELGAUGE_ADDR);
  bool isPresent();

  bool readVoltage(uint16_t &mv);
  bool readPercent(uint16_t &soc);
  bool readCurrent(int16_t &ma);
  bool readTemperatureC(float &temp_c);

  uint16_t voltage_mV();
  uint16_t percent();

private:
  TwoWire *_bus = &Wire;
  uint8_t _addr = F1_FUELGAUGE_ADDR;

  bool readWord(uint8_t cmd, uint16_t &out);
};

class F1LteModem {
public:
  // Raw AT UART mode (UART1 TX=47, RX=48 @ 115200 baud)
  bool begin(F1IOExpander &ioexp, uint32_t baud = 115200);
  void end();
  String sendAT(const String &cmd, uint32_t timeout_ms = 1000);
  HardwareSerial &serial() { return Serial1; }

  // Full LTE-M Cellular Internet via Arduino-ESP32 PPP (LWIP + esp_modem)
  // Once connected, standard HTTPClient / NetworkClient work over cellular!
  bool connectPPP(F1IOExpander &ioexp, const char *apn,
                  const char *sim_pin = nullptr,
                  uint32_t timeout_ms = 60000);
  void disconnectPPP();
  bool isPPPConnected() const { return _pppConnected; }
  IPAddress localIP() const;
  int rssi() const;
  String imei() const;
  String operatorName() const;

private:
  F1IOExpander *_ioexp = nullptr;
  bool _started = false;
  bool _pppConnected = false;
};

class SGWirelessF1 {
public:
  F1Led led;
  F1IOExpander ioexp;
  F1Battery battery;
  F1Lora lora;
  F1LteModem lte;

  // Initializes Serial (optional), internal I2C0 (IOExp + Fuel Gauge),
  // external User I2C1 (GPIO 15/16), and onboard WS2812B RGB LED.
  bool begin(uint32_t serial_baud = 115200, bool init_user_i2c = true);

  TwoWire &internalI2C() { return Wire; }
  TwoWire &userI2C() { return Wire1; }

  // Power on SX1262 via PCAL6408A and configure SPI bus on GPIO 34/35/36/37
  bool beginLoraSPI();

  // Print chip, 16MB Flash, 8MB QSPI PSRAM, I2C devices, and battery summary
  void printSystemInfo(Stream &out = Serial);
};

extern SGWirelessF1 F1;

#endif /* SGWIRELESS_F1_H */
