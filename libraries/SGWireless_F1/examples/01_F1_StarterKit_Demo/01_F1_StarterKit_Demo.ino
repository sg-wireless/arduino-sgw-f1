/*
 * 01_F1_StarterKit_Demo.ino
 * Demonstrates SGWireless_F1 library: system info, RGB LED, IO Expander,
 * BQ27421 battery gauge, and external User I2C1 scanner (GPIO 15/16).
 */

#include <SGWireless_F1.h>

void scanBus(TwoWire &bus, const char *label) {
  Serial.printf("Scanning %s: ", label);
  int n = 0;
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    bus.beginTransmission(addr);
    if (bus.endTransmission() == 0) {
      Serial.printf("0x%02X ", addr);
      n++;
    }
  }
  if (n == 0) Serial.print("(none)");
  Serial.println();
}

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();

  scanBus(F1.internalI2C(), "Internal I2C0 (SDA=8, SCL=7)");
  scanBus(F1.userI2C(),     "External User I2C1 (SDA=15, SCL=16)");
}

void loop() {
  static const uint32_t colors[] = { 0x300000, 0x003000, 0x000030, 0x280028 };
  static const char *names[]     = { "RED", "GREEN", "BLUE", "PURPLE" };
  static int idx = 0;

  F1.led.setHex(colors[idx]);
  Serial.printf("[F1] LED=%-6s | Heap=%u B | Batt=%u mV (%u%%)\n",
                names[idx], ESP.getFreeHeap(),
                F1.battery.voltage_mV(), F1.battery.percent());

  idx = (idx + 1) % 4;
  delay(1000);
}
