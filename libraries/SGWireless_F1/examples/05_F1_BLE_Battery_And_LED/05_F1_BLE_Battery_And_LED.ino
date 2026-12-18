/*
 * 05_F1_BLE_Battery_And_LED.ino
 * Turns the SG Wireless F1 Starter Kit into a Bluetooth Low Energy (BLE)
 * peripheral named "SGW-F1-StarterKit" with:
 *   1. Standard BLE Battery Service (0x180F -> 0x2A19) streaming BQ27421 %
 *   2. Custom RGB LED Service (write 3 bytes [R,G,B] or ASCII "R"/"G"/"B"/"0")
 *
 * Test with any phone BLE app (nRF Connect / LightBlue).
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define BATTERY_SERVICE_UUID    BLEUUID((uint16_t)0x180F)
#define BATTERY_LEVEL_CHAR_UUID BLEUUID((uint16_t)0x2A19)

#define F1_LED_SERVICE_UUID     "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define F1_LED_CHAR_UUID        "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"

BLECharacteristic *pBattChar = nullptr;
bool deviceConnected = false;

class F1ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *pServer) override {
    deviceConnected = true;
    F1.led.setColor(0, 0, 70); // Blue when BLE connected
    Serial.println("[BLE] Client connected!");
  }
  void onDisconnect(BLEServer *pServer) override {
    deviceConnected = false;
    F1.led.setColor(0, 40, 0); // Green when advertising
    Serial.println("[BLE] Client disconnected — restarting advertising...");
    BLEDevice::startAdvertising();
  }
};

class F1LedCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *pChar) override {
    String val = pChar->getValue();
    if (val.length() >= 3) {
      uint8_t r = (uint8_t)val[0];
      uint8_t g = (uint8_t)val[1];
      uint8_t b = (uint8_t)val[2];
      F1.led.setColor(r, g, b);
      Serial.printf("[BLE] Set RGB LED -> (%u, %u, %u)\n", r, g, b);
    } else if (val.length() == 1) {
      char c = toupper(val[0]);
      if (c == 'R')      F1.led.setColor(80, 0, 0);
      else if (c == 'G') F1.led.setColor(0, 80, 0);
      else if (c == 'B') F1.led.setColor(0, 0, 80);
      else               F1.led.off();
      Serial.printf("[BLE] Command '%c'\n", c);
    }
  }
};

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();
  F1.led.setColor(0, 40, 0);

  BLEDevice::init("SGW-F1-StarterKit");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new F1ServerCallbacks());

  // 1. Standard BLE Battery Service (0x180F)
  BLEService *pBattSvc = pServer->createService(BATTERY_SERVICE_UUID);
  pBattChar = pBattSvc->createCharacteristic(
      BATTERY_LEVEL_CHAR_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  pBattChar->addDescriptor(new BLE2902());
  uint8_t initSoc = (uint8_t)F1.battery.percent();
  pBattChar->setValue(&initSoc, 1);
  pBattSvc->start();

  // 2. Custom SGW F1 RGB LED Control Service
  BLEService *pLedSvc = pServer->createService(F1_LED_SERVICE_UUID);
  BLECharacteristic *pLedChar = pLedSvc->createCharacteristic(
      F1_LED_CHAR_UUID, BLECharacteristic::PROPERTY_WRITE);
  pLedChar->setCallbacks(new F1LedCallbacks());
  pLedSvc->start();

  BLEAdvertising *pAdv = BLEDevice::getAdvertising();
  pAdv->addServiceUUID(BATTERY_SERVICE_UUID);
  pAdv->addServiceUUID(F1_LED_SERVICE_UUID);
  pAdv->start();

  Serial.println("[BLE] Advertising as 'SGW-F1-StarterKit'!");
  Serial.println("Connect with nRF Connect / LightBlue to read Battery % or write R/G/B/0.");
}

void loop() {
  if (deviceConnected && pBattChar) {
    uint8_t soc = (uint8_t)F1.battery.percent();
    pBattChar->setValue(&soc, 1);
    pBattChar->notify();
    Serial.printf("[BLE] Notified Battery: %u%% (%u mV)\n",
                  soc, F1.battery.voltage_mV());
  }
  delay(2000);
}
