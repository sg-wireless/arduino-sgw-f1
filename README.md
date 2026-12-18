<<<<<<< HEAD
# arduino-sgw-f1
Official Arduino IDE Board Support Package &amp; Libraries for SG Wireless F1 (SGW3501 / ESP32-S3)
=======
# SG Wireless F1 — Arduino IDE Board Support Package & Library

Official Arduino IDE Board Support Package (**SG Wireless F1 Boards**) and bundled **`SGWireless_F1`** C++ library for the **SG Wireless F1 Starter Kit (SGW3501 / ESP32-S3, 16 MB DIO Flash, 8 MB QSPI PSRAM)**.

---

## For Developers (Install in Arduino IDE)

1. Open **Arduino IDE → Settings (Preferences)** and add this URL to **Additional Boards Manager URLs**:
   ```text
   https://sg-wireless.github.io/arduino-sgw-f1/package_sgw_index.json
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
| **BQ27421 Fuel Gauge** | `0x55` on I2C0 | `F1.battery.voltage_mV()` / `F1.battery.percent()` |
| **External User I2C1** | `SDA = 15`, `SCL = 16` | `F1.userI2C()` (e.g., MPU6050, BME280) |
| **LoRa SX1262 (SPI)** | `NSS = 34`, `MOSI = 35`, `SCK = 36`, `MISO = 37` | `F1.beginLoraSPI()` (`BUSY/DIO1` via `F1.ioexp`) |
| **LTE-M Modem (UART1)** | `TX = 47`, `RX = 48`, `RTS = 33`, `CTS = 6` | `F1.lte.begin(F1.ioexp)` / `F1.lte.sendAT("ATI")` |

---

## For Maintainers (Publishing a Release)

### Option A — Automatic via GitHub Actions (Recommended)
1. Enable **Settings → Pages → Source: Deploy from a branch → `main` / `/docs`**.
2. Push a version tag:
   ```bash
   git tag v1.0.0
   git push origin v1.0.0
   ```
   GitHub Actions (`.github/workflows/release.yml`) automatically downloads Espressif's stable `arduino-esp32` 3.x core, merges SG Wireless F1's `boards.txt`, `variants/`, `tools/partitions/`, and `libraries/SGWireless_F1/`, attaches `sgw-f1-1.0.0.zip` to GitHub Release `v1.0.0`, and commits the updated `docs/package_sgw_index.json` for GitHub Pages.

### Option B — Build Locally
```bash
python3 scripts/build_release.py --version 1.0.0
```
Then upload `dist/sgw-f1-1.0.0.zip` to GitHub Release `v1.0.0` and push the generated `docs/package_sgw_index.json` to `main`.
>>>>>>> 935a4d9 (Initial SG Wireless F1 Arduino BSP and SGWireless_F1 library)
