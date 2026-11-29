#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "DHT.h"
#include <math.h>

// =====================================
// 1. WIFI SETTINGS
// =====================================
// Replace these placeholders with your own Wi-Fi credentials.
// Do not commit real passwords or API keys to a public repository.

const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

WebServer server(80);

// =====================================
// 2. OLED SETTINGS
// =====================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET
);

bool oledReady = false;

// =====================================
// 3. GPIO PINS (UNCHANGED)
// =====================================

#define DHT_PIN 27
#define DHT_TYPE DHT22

#define RAIN_PIN 34
#define LED_PIN 25
#define BUZZER_PIN 26

DHT dht(DHT_PIN, DHT_TYPE);

// =====================================
// 4. RAIN CALIBRATION
// =====================================

#define RAIN_ON_THRESHOLD 2900
#define RAIN_OFF_THRESHOLD 3200

int rainValue = 0;
bool rainDetected = false;

// =====================================
// 5. SENSOR VARIABLES
// =====================================

float temperature = NAN;
float humidity = NAN;

// =====================================
// 6. MOBILE CONTROL
// =====================================

bool ledAuto = true;
bool buzzerAuto = true;

bool manualLed = false;
bool manualBuzzer = false;

bool ledState = false;
bool buzzerState = false;

// =====================================
// 7. BLINK / BEEP TIMING
// =====================================

const unsigned long BLINK_INTERVAL = 500;

unsigned long lastBlinkTime = 0;

bool blinkPhase = false;

// =====================================
// 8. OTHER TIMING
// =====================================

unsigned long lastRainRead = 0;
unsigned long lastDHTRead = 0;
unsigned long lastOLEDUpdate = 0;
unsigned long lastSerialPrint = 0;
unsigned long lastWiFiCheck = 0;

const unsigned long RAIN_INTERVAL = 500;
const unsigned long DHT_INTERVAL = 2500;
const unsigned long OLED_INTERVAL = 1000;

// =====================================
// 9. MOBILE DASHBOARD
// =====================================

const char webpage[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html>
<head>

<meta name="viewport" content="width=device-width, initial-scale=1">

<title>JARVIS Smart System</title>

<style>

* { box-sizing: border-box; }

body {
  font-family: Arial, sans-serif;
  background: #101827;
  color: white;
  margin: 0;
  padding: 15px;
}

h2 {
  text-align: center;
  color: #60a5fa;
}

.card {
  background: #1e293b;
  padding: 17px;
  margin: 12px 0;
  border-radius: 12px;
}

.value {
  font-size: 28px;
  font-weight: bold;
  margin-top: 8px;
}

.status {
  font-size: 21px;
  font-weight: bold;
}

.small {
  color: #94a3b8;
  font-size: 13px;
}

button {
  padding: 12px 8px;
  border: none;
  border-radius: 8px;
  color: white;
  font-size: 14px;
  font-weight: bold;
  cursor: pointer;
}

.controls {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 7px;
  margin-top: 12px;
}

.on { background: #16a34a; }
.off { background: #dc2626; }
.auto { background: #2563eb; }

canvas {
  width: 100%;
  height: 170px;
  background: #0f172a;
  border-radius: 8px;
}

#alert {
  display: none;
  background: #991b1b;
  padding: 15px;
  border-radius: 10px;
  text-align: center;
  font-weight: bold;
}

</style>
</head>

<body>

<h2>🌧️ JARVIS SMART SYSTEM</h2>

<div id="alert">⚠️ RAIN DETECTED!</div>

<div class="card">
  <h3>🌡️ Temperature</h3>
  <div class="value" id="temp">-- °C</div>
</div>

<div class="card">
  <h3>💧 Humidity</h3>
  <div class="value" id="hum">-- %</div>
</div>

<div class="card">
  <h3>🌧️ Rain Sensor</h3>
  <div class="status" id="rain">Checking...</div>
  <p class="small">Raw ADC: <span id="raw">--</span></p>
</div>

<div class="card">
  <h3>💡 LED CONTROL</h3>
  <div class="status" id="ledStatus">--</div>
  <p class="small" id="ledMode">Mode: --</p>

  <div class="controls">
    <button class="on" onclick="control('led','on')">ON</button>
    <button class="off" onclick="control('led','off')">OFF</button>
    <button class="auto" onclick="control('led','auto')">AUTO</button>
  </div>
</div>

<div class="card">
  <h3>🔔 BUZZER CONTROL</h3>
  <div class="status" id="buzzerStatus">--</div>
  <p class="small" id="buzzerMode">Mode: --</p>

  <div class="controls">
    <button class="on" onclick="control('buzzer','on')">ON</button>
    <button class="off" onclick="control('buzzer','off')">OFF</button>
    <button class="auto" onclick="control('buzzer','auto')">AUTO</button>
  </div>
</div>

<div class="card">
  <h3>Temperature History</h3>
  <canvas id="tempChart"></canvas>
</div>

<div class="card">
  <h3>Humidity History</h3>
  <canvas id="humChart"></canvas>
</div>

<div class="card">
  <h3>Rain Sensor History</h3>
  <canvas id="rainChart"></canvas>
</div>

<div class="card">
  <h3>📶 Connection</h3>
  <div id="connection">Connecting...</div>
  <p class="small">Dashboard refreshes every 2 seconds.</p>
</div>

<div class="card">
  <button class="off" style="width:100%" onclick="clearHistory()">
    Clear History
  </button>
</div>

<script>

let historyData = [];

try {
  historyData = JSON.parse(
    localStorage.getItem("rainHistory") || "[]"
  );

  if (!Array.isArray(historyData)) historyData = [];

} catch(e) {
  historyData = [];
}

let lastRain = null;

async function control(device, action) {

  try {

    const response = await fetch(
      "/control?device=" + device +
      "&action=" + action +
      "&t=" + Date.now(),
      {cache: "no-store"}
    );

    if (!response.ok) throw new Error("Control failed");

    const result = await response.json();

    if (!result.success) throw new Error("Command rejected");

    updateData();

  } catch(error) {
    alert("ESP32 connection failed!");
  }
}

async function updateData() {

  try {

    const response = await fetch(
      "/data?t=" + Date.now(),
      {cache: "no-store"}
    );

    if (!response.ok) throw new Error("HTTP error");

    const data = await response.json();

    document.getElementById("temp").innerText =
      data.temperature === null
      ? "-- °C"
      : data.temperature.toFixed(1) + " °C";

    document.getElementById("hum").innerText =
      data.humidity === null
      ? "-- %"
      : data.humidity.toFixed(1) + " %";

    document.getElementById("raw").innerText =
      data.rainValue;

    document.getElementById("rain").innerText =
      data.rainDetected ? "RAIN DETECTED" : "DRY";

    document.getElementById("rain").style.color =
      data.rainDetected ? "#f87171" : "#4ade80";

    document.getElementById("alert").style.display =
      data.rainDetected ? "block" : "none";

    document.getElementById("ledStatus").innerText =
      data.ledOn ? "LED: ON" : "LED: OFF";

    document.getElementById("ledMode").innerText =
      "Mode: " + (data.ledAuto ? "AUTO" : "MANUAL");

    document.getElementById("buzzerStatus").innerText =
      data.buzzerOn ? "BUZZER: ON" : "BUZZER: OFF";

    document.getElementById("buzzerMode").innerText =
      "Mode: " + (data.buzzerAuto ? "AUTO" : "MANUAL");

    document.getElementById("connection").innerText =
      "ESP32 Connected | IP: " + data.ip;

    if (lastRain === false && data.rainDetected) {

      if ("Notification" in window &&
          Notification.permission === "granted") {

        new Notification("JARVIS Rain Alert", {
          body: "Rain detected!"
        });

      }
    }

    lastRain = data.rainDetected;

    const now = Date.now();

    if (
      historyData.length === 0 ||
      now - historyData[historyData.length - 1].time >= 30000
    ) {

      historyData.push({
        time: now,
        temperature: data.temperature,
        humidity: data.humidity,
        rainValue: data.rainValue
      });

      const cutoff = now - 24 * 60 * 60 * 1000;

      historyData = historyData.filter(
        item => item.time >= cutoff
      );

      localStorage.setItem(
        "rainHistory",
        JSON.stringify(historyData)
      );

      drawAllCharts();
    }

  } catch(error) {

    document.getElementById("connection").innerText =
      "Connection Lost!";

  }
}

function drawChart(id, key, label) {

  const canvas = document.getElementById(id);
  const ctx = canvas.getContext("2d");

  const width = canvas.clientWidth || 300;
  const height = 170;
  const dpr = window.devicePixelRatio || 1;

  canvas.width = width * dpr;
  canvas.height = height * dpr;

  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, width, height);

  const values = historyData.filter(item =>
    typeof item[key] === "number" &&
    Number.isFinite(item[key])
  ).slice(-100);

  ctx.strokeStyle = "#475569";
  ctx.beginPath();
  ctx.moveTo(35, 12);
  ctx.lineTo(35, 140);
  ctx.lineTo(width - 8, 140);
  ctx.stroke();

  if (values.length < 2) {

    ctx.fillStyle = "#94a3b8";
    ctx.fillText("Collecting history...", 45, 80);
    return;
  }

  let min = Math.min(...values.map(v => v[key]));
  let max = Math.max(...values.map(v => v[key]));

  if (min === max) {
    min -= 1;
    max += 1;
  }

  const graphWidth = width - 48;
  const graphHeight = 115;

  ctx.strokeStyle = "#38bdf8";
  ctx.lineWidth = 2;
  ctx.beginPath();

  values.forEach((item, index) => {

    const x = 35 +
      index / (values.length - 1) * graphWidth;

    const y = 12 + graphHeight -
      ((item[key] - min) / (max - min)) * graphHeight;

    if (index === 0) ctx.moveTo(x, y);
    else ctx.lineTo(x, y);

  });

  ctx.stroke();

  ctx.fillStyle = "#cbd5e1";
  ctx.font = "11px Arial";
  ctx.fillText(label + ": " + max.toFixed(1), 5, 10);
  ctx.fillText(min.toFixed(1), 5, 140);
}

function drawAllCharts() {

  drawChart("tempChart", "temperature", "Temp °C");
  drawChart("humChart", "humidity", "Humidity %");
  drawChart("rainChart", "rainValue", "Rain ADC");

}

function clearHistory() {

  if (!confirm("Clear all saved history?")) return;

  historyData = [];
  localStorage.removeItem("rainHistory");
  drawAllCharts();
}

window.addEventListener("resize", drawAllCharts);

drawAllCharts();
updateData();

setInterval(updateData, 2000);

</script>

</body>
</html>

)rawliteral";

// =====================================
// 10. READ RAIN SENSOR
// =====================================

int readRainSensor() {

  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(RAIN_PIN);
    delayMicroseconds(500);
  }

  return total / 10;
}

// =====================================
// 11. RAIN DETECTION
// =====================================

void updateRainStatus() {

  rainValue = readRainSensor();

  if (!rainDetected &&
      rainValue < RAIN_ON_THRESHOLD) {

    rainDetected = true;
    Serial.println("RAIN DETECTED!");

  }

  else if (rainDetected &&
           rainValue > RAIN_OFF_THRESHOLD) {

    rainDetected = false;
    Serial.println("WEATHER DRY");

  }
}

// =====================================
// 12. DHT22
// =====================================

void updateDHT() {

  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (!isnan(t)) temperature = t;
  if (!isnan(h)) humidity = h;

}

// =====================================
// 13. LED AND BUZZER BLINK CONTROL
// =====================================

void updateOutputs() {

  unsigned long now = millis();

  // Reset blinking when rain is absent
  // or when both outputs are manually controlled.

  bool needBlink =
    (ledAuto || buzzerAuto) && rainDetected;

  if (needBlink) {

    if (now - lastBlinkTime >= BLINK_INTERVAL) {

      lastBlinkTime = now;
      blinkPhase = !blinkPhase;

    }

  } else {

    blinkPhase = false;
    lastBlinkTime = now;

  }

  // LED:
  // AUTO = blink with rain
  // MANUAL = constant ON/OFF

  ledState = ledAuto
    ? (rainDetected && blinkPhase)
    : manualLed;

  // Buzzer:
  // AUTO = beep with rain
  // MANUAL = constant ON/OFF

  buzzerState = buzzerAuto
    ? (rainDetected && blinkPhase)
    : manualBuzzer;

  digitalWrite(
    LED_PIN,
    ledState ? HIGH : LOW
  );

  digitalWrite(
    BUZZER_PIN,
    buzzerState ? HIGH : LOW
  );

}

// =====================================
// 14. OLED
// =====================================

void updateOLED() {

  if (!oledReady) return;

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);

  display.print("T:");

  if (isnan(temperature)) display.print("--");
  else display.print(temperature, 1);

  display.print("C H:");

  if (isnan(humidity)) display.print("--");
  else display.print(humidity, 0);

  display.print("%");

  display.setCursor(0, 8);

  display.print("RAIN:");
  display.print(rainDetected ? "DETECTED" : "DRY");

  display.setCursor(0, 16);

  display.print("LED:");
  display.print(ledState ? "ON" : "OFF");

  display.print(" BUZ:");
  display.print(buzzerState ? "ON" : "OFF");

  display.setCursor(0, 24);

  if (WiFi.status() == WL_CONNECTED) {
    display.print("IP:");
    display.print(WiFi.localIP());
  } else {
    display.print("WiFi DISCONNECTED");
  }

  display.display();

}

// =====================================
// 15. SENSOR DATA API
// =====================================

void handleSensorData() {

  String json = "{";

  json += "\"temperature\":";

  if (isnan(temperature)) json += "null";
  else json += String(temperature, 1);

  json += ",\"humidity\":";

  if (isnan(humidity)) json += "null";
  else json += String(humidity, 1);

  json += ",\"rainValue\":";
  json += String(rainValue);

  json += ",\"rainDetected\":";
  json += rainDetected ? "true" : "false";

  json += ",\"ledOn\":";
  json += ledState ? "true" : "false";

  json += ",\"buzzerOn\":";
  json += buzzerState ? "true" : "false";

  json += ",\"ledAuto\":";
  json += ledAuto ? "true" : "false";

  json += ",\"buzzerAuto\":";
  json += buzzerAuto ? "true" : "false";

  json += ",\"ip\":\"";
  json += WiFi.localIP().toString();
  json += "\"";

  json += "}";

  server.sendHeader("Cache-Control", "no-store");

  server.send(200, "application/json", json);

}

// =====================================
// 16. MOBILE CONTROL API
// =====================================

void handleControl() {

  if (!server.hasArg("device") ||
      !server.hasArg("action")) {

    server.send(
      400,
      "application/json",
      "{\"success\":false}"
    );

    return;
  }

  String device = server.arg("device");
  String action = server.arg("action");

  bool valid = true;

  if (device == "led") {

    if (action == "on") {
      ledAuto = false;
      manualLed = true;
    }

    else if (action == "off") {
      ledAuto = false;
      manualLed = false;
    }

    else if (action == "auto") {
      ledAuto = true;
    }

    else valid = false;

  }

  else if (device == "buzzer") {

    if (action == "on") {
      buzzerAuto = false;
      manualBuzzer = true;
    }

    else if (action == "off") {
      buzzerAuto = false;
      manualBuzzer = false;
    }

    else if (action == "auto") {
      buzzerAuto = true;
    }

    else valid = false;

  }

  else valid = false;

  if (!valid) {

    server.send(
      400,
      "application/json",
      "{\"success\":false}"
    );

    return;
  }

  updateOutputs();
  updateOLED();

  Serial.print("Mobile Control: ");
  Serial.print(device);
  Serial.print(" = ");
  Serial.println(action);

  server.send(
    200,
    "application/json",
    "{\"success\":true}"
  );

}

// =====================================
// 17. WIFI CONNECTION
// =====================================

void connectWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.println();
  Serial.println("Connecting to phone hotspot...");

  unsigned long startTime = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startTime < 20000
  ) {

    delay(500);
    Serial.print(".");

  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi CONNECTED!");

    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("WiFi connection failed.");

  }

}

// =====================================
// 18. SETUP
// =====================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("JARVIS SMART SYSTEM STARTING");

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RAIN_PIN, INPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  analogReadResolution(12);

  analogSetPinAttenuation(
    RAIN_PIN,
    ADC_11db
  );

  dht.begin();

  Wire.begin(32, 33);

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  if (oledReady) {

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("JARVIS SYSTEM");
    display.println("Starting...");
    display.display();

    Serial.println("OLED OK");

  } else {

    Serial.println("OLED INITIALIZATION FAILED!");

  }

  updateRainStatus();
  updateDHT();
  updateOutputs();
  updateOLED();

  connectWiFi();

  server.on("/", HTTP_GET, []() {

    server.send_P(
      200,
      "text/html",
      webpage
    );

  });

  server.on("/data", HTTP_GET, handleSensorData);

  server.on("/control", HTTP_GET, handleControl);

  server.onNotFound([]() {

    server.send(
      404,
      "text/plain",
      "Page not found"
    );

  });

  server.begin();

  Serial.println("WEB SERVER STARTED");

  if (WiFi.status() == WL_CONNECTED) {

    Serial.print("OPEN THIS IP IN PHONE: ");
    Serial.println(WiFi.localIP());

  }

}

// =====================================
// 19. MAIN LOOP
// =====================================

void loop() {

  server.handleClient();

  unsigned long now = millis();

  // Rain sensor
  if (now - lastRainRead >= RAIN_INTERVAL) {

    lastRainRead = now;

    updateRainStatus();

  }

  // LED and buzzer blink independently
  // of sensor reading and web server.

  updateOutputs();

  // DHT22
  if (now - lastDHTRead >= DHT_INTERVAL) {

    lastDHTRead = now;

    updateDHT();

  }

  // OLED
  if (now - lastOLEDUpdate >= OLED_INTERVAL) {

    lastOLEDUpdate = now;

    updateOLED();

  }

  // Serial Monitor
  if (now - lastSerialPrint >= 3000) {

    lastSerialPrint = now;

    Serial.println();
    Serial.println("------ SENSOR READINGS ------");

    Serial.print("Temperature: ");

    if (isnan(temperature)) Serial.println("DHT ERROR");
    else {
      Serial.print(temperature);
      Serial.println(" C");
    }

    Serial.print("Humidity: ");

    if (isnan(humidity)) Serial.println("DHT ERROR");
    else {
      Serial.print(humidity);
      Serial.println(" %");
    }

    Serial.print("Rain ADC: ");
    Serial.println(rainValue);

    Serial.print("Rain Status: ");
    Serial.println(rainDetected ? "DETECTED" : "DRY");

    Serial.print("LED: ");
    Serial.println(ledState ? "ON" : "OFF");

    Serial.print("BUZZER: ");
    Serial.println(buzzerState ? "ON" : "OFF");

    Serial.println("-----------------------------");

  }

  // WiFi reconnect
  if (
    WiFi.status() != WL_CONNECTED &&
    now - lastWiFiCheck >= 10000
  ) {

    lastWiFiCheck = now;

    Serial.println("WiFi disconnected. Reconnecting...");

    WiFi.reconnect();

  }

}
