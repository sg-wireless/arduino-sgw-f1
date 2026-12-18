/*
 * 03_F1_WiFi_Web_Dashboard.ino
 * Runs a live Web Dashboard on the SG Wireless F1 Starter Kit (SGW3501).
 *
 * Features:
 *   - Works out-of-the-box in Access Point mode ("SGW-F1-Demo" / "sgwireless123")
 *     OR connects to your existing Wi-Fi if you set WIFI_SSID below.
 *   - Control the onboard WS2812B RGB LED (GPIO 21) from your phone/browser.
 *   - Live JSON telemetry: BQ27421 Battery mV / %, 8 MB QSPI PSRAM, Heap, Uptime.
 *
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>
#include <WiFi.h>
#include <WebServer.h>

// Leave empty to auto-start an F1 Wi-Fi hotspot ("SGW-F1-Demo" -> http://192.168.4.1)
const char *WIFI_SSID = "";
const char *WIFI_PASS = "";

const char *AP_SSID = "SGW-F1-Demo";
const char *AP_PASS = "sgwireless123";

WebServer server(80);
String currentColorName = "GREEN";

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head>
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>SG Wireless F1 Dashboard</title>
  <style>
    body{font-family:-apple-system,sans-serif;max-width:520px;margin:28px auto;padding:0 16px;background:#0f172a;color:#e2e8f0}
    h1{font-size:22px;margin-bottom:4px;color:#38bdf8}
    .sub{color:#94a3b8;font-size:13px;margin-bottom:18px}
    .card{background:#1e293b;border-radius:12px;padding:16px;margin-bottom:14px}
    .grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
    .metric{background:#0f172a;border-radius:8px;padding:10px}
    .lbl{font-size:11px;color:#94a3b8;text-transform:uppercase}
    .val{font-size:18px;font-weight:700;margin-top:4px}
    .btns{display:flex;flex-wrap:wrap;gap:8px;margin-top:10px}
    button{border:0;border-radius:8px;padding:10px 14px;font-weight:700;color:#fff;cursor:pointer;flex:1;min-width:80px}
  </style>
</head>
<body>
  <h1>SG Wireless F1 Starter Kit</h1>
  <div class="sub">ESP32-S3 • 16 MB Flash • 8 MB QSPI PSRAM • Arduino Web Dashboard</div>

  <div class="card">
    <div class="lbl">Onboard WS2812B RGB LED (GPIO 21)</div>
    <div class="btns">
      <button style="background:#ef4444" onclick="setLed(80,0,0,'RED')">Red</button>
      <button style="background:#22c55e" onclick="setLed(0,80,0,'GREEN')">Green</button>
      <button style="background:#3b82f6" onclick="setLed(0,0,80,'BLUE')">Blue</button>
      <button style="background:#a855f7" onclick="setLed(60,0,60,'PURPLE')">Purple</button>
      <button style="background:#475569" onclick="setLed(0,0,0,'OFF')">Off</button>
    </div>
  </div>

  <div class="card">
    <div class="grid">
      <div class="metric"><div class="lbl">Battery</div><div class="val" id="batt">--</div></div>
      <div class="metric"><div class="lbl">LED State</div><div class="val" id="led">--</div></div>
      <div class="metric"><div class="lbl">Free Heap</div><div class="val" id="heap">--</div></div>
      <div class="metric"><div class="lbl">Free PSRAM</div><div class="val" id="psram">--</div></div>
    </div>
  </div>

  <script>
    async function refresh() {
      const r = await fetch('/api/status');
      const d = await r.json();
      document.getElementById('batt').textContent = d.batt_mv + ' mV (' + d.batt_pct + '%)';
      document.getElementById('led').textContent = d.led;
      document.getElementById('heap').textContent = Math.round(d.heap/1024) + ' KB';
      document.getElementById('psram').textContent = (d.psram/1048576).toFixed(2) + ' MB';
    }
    async function setLed(r,g,b,name) {
      await fetch(`/api/led?r=${r}&g=${g}&b=${b}&name=${name}`);
      refresh();
    }
    refresh();
    setInterval(refresh, 2000);
  </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", INDEX_HTML);
}

void handleStatus() {
  String json = "{";
  json += "\"batt_mv\":" + String(F1.battery.voltage_mV()) + ",";
  json += "\"batt_pct\":" + String(F1.battery.percent()) + ",";
  json += "\"heap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"psram\":" + String(ESP.getFreePsram()) + ",";
  json += "\"uptime_s\":" + String(millis() / 1000) + ",";
  json += "\"led\":\"" + currentColorName + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void handleLed() {
  int r = server.hasArg("r") ? server.arg("r").toInt() : 0;
  int g = server.hasArg("g") ? server.arg("g").toInt() : 0;
  int b = server.hasArg("b") ? server.arg("b").toInt() : 0;
  currentColorName = server.hasArg("name") ? server.arg("name") : "CUSTOM";
  F1.led.setColor((uint8_t)constrain(r, 0, 255),
                  (uint8_t)constrain(g, 0, 255),
                  (uint8_t)constrain(b, 0, 255));
  server.send(200, "application/json", "{\"ok\":true}");
}

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();
  F1.led.setColor(0, 50, 0);

  if (strlen(WIFI_SSID) > 0) {
    Serial.printf("Connecting to Wi-Fi '%s'...", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
      delay(300);
      Serial.print(".");
    }
    Serial.println();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("Wi-Fi connected! Open http://%s\n", WiFi.localIP().toString().c_str());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.printf("Started Wi-Fi AP: SSID='%s' Password='%s'\n", AP_SSID, AP_PASS);
    Serial.printf("Open http://%s in your browser!\n", WiFi.softAPIP().toString().c_str());
  }

  server.on("/", handleRoot);
  server.on("/api/status", handleStatus);
  server.on("/api/led", handleLed);
  server.begin();
}

void loop() {
  server.handleClient();
  delay(5);
}
