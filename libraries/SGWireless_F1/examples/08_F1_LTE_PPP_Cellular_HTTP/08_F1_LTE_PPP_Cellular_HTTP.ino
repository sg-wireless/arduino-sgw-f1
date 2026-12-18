/*
 * 08_F1_LTE_PPP_Cellular_HTTP.ino
 * Full LTE-M Cellular Internet demo on SG Wireless F1 Starter Kit (SGW3501)!
 *
 * Uses F1's Sequans Monarch LTE-M modem (UART1 TX=47, RX=48, RTS=33, CTS=6,
 * powered via PCAL6408A P1/P3) together with Arduino-ESP32's built-in LWIP PPP
 * stack so standard Arduino HTTPClient works directly over cellular!
 *
 * Before running:
 *   1. Insert an activated LTE-M SIM card & attach the LTE antenna.
 *   2. Set LTE_APN below to your carrier/IoT SIM APN (e.g., "iot.1nce.net", "hologram").
 *
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>
#include <PPP.h>
#include <HTTPClient.h>

// Set your SIM card's APN here:
static const char *LTE_APN  = "iot.1nce.net";
static const char *SIM_PIN  = ""; // Leave empty if SIM has no PIN
static const char *TEST_URL = "http://httpbin.org/get";

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();
  F1.led.setColor(50, 30, 0); // Amber while connecting LTE

  Serial.printf("Powering on LTE-M modem & connecting PPP (APN='%s')...\n", LTE_APN);
  if (!F1.lte.connectPPP(F1.ioexp, LTE_APN, SIM_PIN, 60000)) {
    Serial.println("ERROR: LTE PPP connection failed (check SIM, APN, and LTE antenna).");
    F1.led.setColor(80, 0, 0);
    return;
  }

  F1.led.setColor(0, 60, 0); // Green when LTE connected
  Serial.println("LTE-M Cellular PPP Connected!");
  Serial.printf("  IP Address: %s\n", F1.lte.localIP().toString().c_str());
  Serial.printf("  Operator:   %s\n", F1.lte.operatorName().c_str());
  Serial.printf("  IMEI:       %s\n", F1.lte.imei().c_str());
  Serial.printf("  RSSI:       %d\n\n", F1.lte.rssi());
}

void loop() {
  if (!F1.lte.isPPPConnected()) {
    delay(5000);
    return;
  }

  Serial.printf("[LTE HTTP] GET %s ...\n", TEST_URL);
  HTTPClient http;
  if (http.begin(TEST_URL)) {
    int code = http.GET();
    Serial.printf("[LTE HTTP] Status = %d\n", code);
    if (code > 0) {
      String body = http.getString();
      Serial.printf("[LTE HTTP] Received %u bytes:\n%s\n",
                    (unsigned)body.length(), body.substring(0, 200).c_str());
      F1.led.setColor(0, 0, 70);
      delay(300);
      F1.led.setColor(0, 50, 0);
    }
    http.end();
  }

  delay(30000);
}
