/*
 * F1Lora.h — Native SX1262 LoRa P2P Driver for SG Wireless F1 (SGW3501 / ESP32-S3)
 *
 * Verified F1 hardware wiring (from sg-sdk):
 *   - SPI:   NSS = GPIO 34, MOSI = GPIO 35, SCK = GPIO 36, MISO = GPIO 37 (8 MHz, Mode 0)
 *   - IOExp: PCAL6408A @ 0x21 (P0=POWER, P2=NRESET, P5=DIO1, P6=BUSY)
 *   - RF:    DC-DC regulator, DIO3 TCXO @ 1.7V, DIO2 RF switch control
 */

#ifndef F1_LORA_H
#define F1_LORA_H

#include <Arduino.h>
#include <SPI.h>

class F1IOExpander;

class F1Lora {
public:
  // Initialize onboard SX1262 LoRa radio (default 923.2 MHz AS923, SF7, BW 125 kHz, +14 dBm)
  bool begin(F1IOExpander &ioexp,
             uint32_t freq_hz = 923200000UL,
             uint8_t sf = 7,
             uint16_t bw_khz = 125,
             int8_t tx_power_dbm = 14);

  // Power off SX1262 via PCAL6408A
  void end();

  // Transmit a LoRa packet (blocking until TX_DONE or timeout)
  bool send(const uint8_t *data, uint8_t len, uint32_t timeout_ms = 3000);
  bool sendString(const String &msg, uint32_t timeout_ms = 3000);

  // Listen for a LoRa packet (returns received byte count, or 0 on timeout/CRC error)
  int receive(uint8_t *buf, uint8_t max_len, uint32_t timeout_ms = 3000);
  bool receiveString(String &out, uint32_t timeout_ms = 3000);

  // Diagnostics
  uint8_t readStatus();
  int16_t lastRssi() const { return _lastRssi; }
  float   lastSnr()  const { return _lastSnr;  }
  bool    isReady()  const { return _ready;    }

private:
  F1IOExpander *_ioexp = nullptr;
  bool _ready = false;
  uint8_t _sf = 7;
  uint16_t _bwKhz = 125;
  int16_t _lastRssi = 0;
  float _lastSnr = 0.0f;

  bool waitNotBusy(uint32_t timeout_ms = 1000);
  void writeCmd(uint8_t opcode, const uint8_t *params, uint8_t len);
  void readCmd(uint8_t opcode, uint8_t *out, uint8_t len);
  void writeBuffer(uint8_t offset, const uint8_t *data, uint8_t len);
  void readBuffer(uint8_t offset, uint8_t *data, uint8_t len);
  uint16_t getIrqStatus();
  void clearIrqStatus(uint16_t mask);
  void setPacketParams(uint8_t payload_len);
};

#endif /* F1_LORA_H */
