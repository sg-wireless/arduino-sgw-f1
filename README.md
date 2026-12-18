# SG Wireless F1 — Arduino IDE Board Support Package & Library

Official Arduino IDE Board Support Package (**SG Wireless F1 Boards**) and bundled **`SGWireless_F1`** C++ library for the **SG Wireless F1 Starter Kit (SGW3501 / ESP32-S3, 16 MB DIO Flash, 8 MB QSPI PSRAM)**.

---

## For Developers (Install in Arduino IDE)

1. Open **Arduino IDE → Settings (Preferences)** and add this URL to **Additional Boards Manager URLs**:
   ```text
   https://raw.githubusercontent.com/sg-wireless/arduino-sgw-f1/main/docs/package_sgw_index.json
   ```
2. Open **Tools → Board → Boards Manager**, search for **`SG Wireless`**, and install **SG Wireless F1 Boards**.
3. Select **Tools → Board → SG Wireless F1 Boards → SG Wireless F1 Starter Kit (SGW3501)**.
4. Select your serial port (`/dev/cu.SLAB_USBtoUART` on macOS, `COMx` on Windows).
5. Open **File → Examples → SGWireless_F1 → 01_F1_StarterKit_Demo** and click **Upload**.

---

## Verified F1 Starter Kit Hardware Pinout

| Subsystem | Pins / Address | Library API (`#include <SGWireless_F1.h>`) |
| :--- | :--- | :--- |
| **WS2812B RGB LED** | `GPIO 21` | `F1.led.setColor(r, g, b)` / `F1.led.setHex(0x004000)` |
| **Internal I2C0** | `SDA = 8`, `SCL = 7`, `INT = 9` | `F1.internalI2C()` |
| **PCAL6408A IO Expander** | `0x21` on I2C0 | `F1.ioexp.setLoraPower(true)` / `F1.ioexp.setLtePower(true)` |
| **BQ27421 Fuel Gauge** | `0x55` on I2C1 (`SDA = 15`, `SCL = 16`) | `F1.battery.voltage_mV()` / `F1.battery.percent()` |
| **External User I2C1** | `SDA = 15`, `SCL = 16` | `F1.userI2C()` (e.g., MPU6050, BME280) |
| **LoRa SX1262 (SPI)** | `NSS = 34`, `MOSI = 35`, `SCK = 36`, `MISO = 37` | `F1.lora.begin(F1.ioexp)` / `F1.lora.sendString()` / `receiveString()` |
| **LTE-M Modem (UART1)** | `TX = 47`, `RX = 48`, `RTS = 33`, `CTS = 6` | `F1.lte.connectPPP(F1.ioexp, apn)` / `F1.lte.sendAT()` |

---

## Included Examples (`File → Examples → SGWireless_F1`)

| Example | What It Demonstrates |
| :--- | :--- |
| **`01_F1_StarterKit_Demo`** | Chip/16 MB Flash/8 MB QSPI PSRAM info, RGB LED cycle, I2C0 & I2C1 scan, BQ27421 battery |
| **`02_F1_LoRa_LTE_Power_Test`** | PCAL6408A power/reset control for LoRa SX1262 (SPI) and Sequans LTE-M modem (UART1 `ATI`) |
| **`03_F1_WiFi_Web_Dashboard`** | Built-in Wi-Fi AP/STA web server (`http://192.168.4.1`) to control RGB LED & monitor Battery/PSRAM |
| **`04_F1_MPU6050_Vibration_Monitor`** | Reads MPU6050 (`0x68`) on User I2C1 (`GPIO 15/16`), computes vibration RMS, drives RGB LED + Serial Plotter |
| **`05_F1_BLE_Battery_And_LED`** | BLE peripheral (`SGW-F1-StarterKit`) with standard Battery Service (`0x180F`) + RGB LED control |
| **`06_F1_DeepSleep_LowPower_Battery`** | Powers down LoRa/LTE rails via PCAL6408A, logs battery + RTC wake counter, enters 10 s Deep Sleep |
| **`07_F1_LoRa_SX1262_P2P_PingPong`** | Native SX1262 LoRa P2P TX/RX transceiver (`923.2 MHz` AS923 / EU868 / US915) with RSSI & SNR |
| **`08_F1_LTE_PPP_Cellular_HTTP`** | Full LTE-M cellular internet via Sequans Monarch + LWIP `PPP` + `HTTPClient` GET |
| **`09_F1_EdgeAI_Motor_Fault_CNN`** | On-device 256-pt FFT + 3-class Neural Network (`IDLE`/`NORMAL`/`FAULT`) with MPU6050 & auto-demo fallback |
| **`10_F1_EdgeAI_Voice_Fall_Detector`** | Elder-care INMP441 I2S Mic + Wake-on-DSP VAD + 4-class spectral Neural Network (`SILENCE`/`SPEECH`/`DISTRESS_ALERT`/`FALL_IMPACT`) |

---

## For Maintainers (Building a Release Locally)

```bash
python3 scripts/build_release.py --version 1.0.0 --repo sg-wireless/arduino-sgw-f1
```
Then upload `dist/sgw-f1-1.0.0.zip` to GitHub Release `v1.0.0` and update `docs/package_sgw_index.json` on `main`.
