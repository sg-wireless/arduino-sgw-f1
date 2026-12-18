/*
 * 07_F1_LoRa_SX1262_P2P_PingPong.ino
 * Real SX1262 LoRa P2P Transceiver demo using SGWireless_F1's built-in F1Lora driver!
 *
 * Uses F1's verified hardware configuration automatically:
 *   - SPI:   NSS=34, MOSI=35, SCK=36, MISO=37 (8 MHz)
 *   - IOExp: PCAL6408A (P0=POWER, P2=NRESET, P5=DIO1, P6=BUSY)
 *   - RF:    DC-DC regulator, DIO3 TCXO @ 1.7V, DIO2 RF switch
 *
 * Usage:
 *   - Attach the LoRa antenna to the F1 Starter Kit BEFORE transmitting!
 *   - Flash one F1 with IS_SENDER = true, and a second F1 with IS_SENDER = false
 *     (or run a single F1 to verify SX1262 init, chip status, and TX).
 *
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>

// Set to true on Board A (Sender) and false on Board B (Receiver)
static constexpr bool     IS_SENDER     = true;

// Pick your region frequency:
//   AS923 (HK/JP/SG): 923200000UL | US915: 915000000UL | EU868: 868100000UL
static constexpr uint32_t LORA_FREQ_HZ  = 923200000UL;
static constexpr uint8_t  LORA_SF       = 7;    // SF7..SF12
static constexpr uint16_t LORA_BW_KHZ   = 125;  // 125, 250, or 500 kHz
static constexpr int8_t   LORA_TX_DBM   = 14;   // -9..+22 dBm

uint32_t packetCounter = 0;

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();

  Serial.printf("Initializing onboard SX1262 @ %.3f MHz (SF%u, BW%u kHz, +%d dBm)...\n",
                LORA_FREQ_HZ / 1e6f, LORA_SF, LORA_BW_KHZ, LORA_TX_DBM);

  if (!F1.lora.begin(F1.ioexp, LORA_FREQ_HZ, LORA_SF, LORA_BW_KHZ, LORA_TX_DBM)) {
    Serial.println("ERROR: SX1262 LoRa radio did not respond!");
    F1.led.setColor(80, 0, 0);
    while (true) delay(1000);
  }

  Serial.printf("SX1262 OK! Chip Status = 0x%02X | Role = %s\n\n",
                F1.lora.readStatus(), IS_SENDER ? "SENDER" : "RECEIVER");
  F1.led.setColor(0, 50, 0);
}

void loop() {
  if (IS_SENDER) {
    String msg = "SGW-F1 #" + String(++packetCounter) +
                 " Batt=" + String(F1.battery.voltage_mV()) + "mV";
    F1.led.setColor(0, 0, 70); // Blue during TX
    Serial.printf("[LoRa TX] Sending: '%s' ... ", msg.c_str());

    if (F1.lora.sendString(msg, 3000)) {
      Serial.println("OK! Listening for PONG (1.5s)...");
      F1.led.setColor(0, 50, 0);

      String reply;
      if (F1.lora.receiveString(reply, 1500)) {
        Serial.printf("[LoRa RX] Reply: '%s' | RSSI=%d dBm | SNR=%.2f dB\n",
                      reply.c_str(), F1.lora.lastRssi(), F1.lora.lastSnr());
        F1.led.setColor(40, 0, 60); // Purple on ACK
      }
    } else {
      Serial.println("TX TIMEOUT");
      F1.led.setColor(80, 0, 0);
    }
    delay(2000);
  } else {
    // Receiver mode: listen continuously and reply with PONG
    String rx;
    if (F1.lora.receiveString(rx, 5000)) {
      F1.led.setColor(40, 0, 60);
      Serial.printf("[LoRa RX] '%s' | RSSI=%d dBm | SNR=%.2f dB\n",
                    rx.c_str(), F1.lora.lastRssi(), F1.lora.lastSnr());

      String pong = "PONG RSSI=" + String(F1.lora.lastRssi()) + "dBm";
      if (F1.lora.sendString(pong, 2000)) {
        Serial.printf("[LoRa TX] Sent '%s'\n", pong.c_str());
      }
      F1.led.setColor(0, 40, 0);
    }
  }
}
