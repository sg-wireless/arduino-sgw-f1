/*
 * 06_F1_DeepSleep_LowPower_Battery.ino
 * Demonstrates ultra-low-power field operation on SG Wireless F1 Starter Kit:
 *   1. Tracks wake cycles across Deep Sleep in RTC memory.
 *   2. Ensures LoRa & LTE power rails are turned OFF via PCAL6408A (I2C0).
 *   3. Reads BQ27421 battery voltage / SoC / temperature on I2C1.
 *   4. Briefly flashes the onboard RGB LED Green, turns it OFF, and sleeps 10 s.
 *
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>
#include <esp_sleep.h>

static constexpr uint64_t SLEEP_SECONDS = 10;

// Preserved across ESP32-S3 Deep Sleep resets
RTC_DATA_ATTR uint32_t bootCount = 0;

void setup() {
  bootCount++;
  F1.begin(115200);

  // Power down unused LoRa & LTE rails via PCAL6408A for minimum sleep current
  F1.ioexp.setLoraPower(false);
  F1.ioexp.setLtePower(false);
  F1.ioexp.setSecureElementPower(false);

  // Brief green status blink
  F1.led.setColor(0, 60, 0);

  uint16_t mv = 0, soc = 0;
  float tc = 0.0f;
  bool hasBatt = F1.battery.readVoltage(mv) && F1.battery.readPercent(soc);
  F1.battery.readTemperatureC(tc);

  Serial.println("\n--- SG Wireless F1 Low-Power Wakeup ---");
  Serial.printf("Boot #%lu | Wakeup Cause: %d\n",
                (unsigned long)bootCount, (int)esp_sleep_get_wakeup_cause());
  if (hasBatt) {
    Serial.printf("Battery: %u mV | %u%% | %.1f C\n", mv, soc, tc);
  } else {
    Serial.println("Battery: BQ27421 not detected (USB powered without battery?)");
  }
  Serial.printf("Turning off LED & entering Deep Sleep for %llu seconds...\n",
                SLEEP_SECONDS);
  Serial.flush();

  delay(200);
  F1.led.off();
  delay(50);

  esp_sleep_enable_timer_wakeup(SLEEP_SECONDS * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {
  // Never reached in Deep Sleep mode
}
