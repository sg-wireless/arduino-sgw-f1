/*
 * 02_F1_LoRa_LTE_Power_Test.ino
 * Demonstrates powering & checking the onboard SX1262 LoRa radio (SPI)
 * and Sequans LTE-M modem (UART1 AT) via the PCAL6408A IO Expander.
 */

#include <SGWireless_F1.h>

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();

  // 1. Power up LoRa SX1262 via PCAL6408A P0/P2 and configure SPI (GPIO 34-37)
  Serial.println("Enabling LoRa SX1262 rail & SPI...");
  if (F1.beginLoraSPI()) {
    Serial.printf("LoRa BUSY=%d | DIO1=%d\n",
                  F1.ioexp.isLoraBusy(), F1.ioexp.isLoraInterrupt());
  }
  F1.ioexp.setLoraPower(false);

  // 2. Power up LTE-M modem via PCAL6408A P1/P3 and send AT check on UART1
  Serial.println("\nEnabling LTE-M modem rail (waiting 3s for modem boot)...");
  if (F1.lte.begin(F1.ioexp, 115200)) {
    delay(3000);
    String resp = F1.lte.sendAT("ATI", 1500);
    Serial.println("LTE ATI response:");
    Serial.println(resp.length() ? resp : "(no response yet — modem may still be booting)");
  }
}

void loop() {
  F1.led.setColor(0, 30, 30);
  delay(500);
  F1.led.off();
  delay(1500);
}
