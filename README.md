# ESP32 Smart Early Rain Warning System

An ESP32-based weather-monitoring and rain-alert project. It reads a rain sensor and DHT22, displays readings on an SSD1306 OLED, and provides a local web dashboard for monitoring and manual/automatic LED and buzzer control.

## Features

- Rain detection using an analog rain-sensor output
- Temperature and relative-humidity readings from a DHT22
- 128 × 32 SSD1306 OLED status display
- ESP32-hosted web dashboard
- LED and buzzer controls: ON, OFF, and AUTO
- Automatic blinking/beeping when rain is detected
- Browser-side temperature, humidity, and rain-sensor history (stored locally in the browser)

## Hardware and pin connections

| Component | ESP32 connection |
|---|---:|
| DHT22 data | GPIO 27 |
| Rain sensor analog output | GPIO 34 |
| LED | GPIO 25 |
| Buzzer | GPIO 26 |
| OLED SDA | GPIO 32 |
| OLED SCL | GPIO 33 |
| OLED VCC | 3V3 |
| OLED GND | GND |

Use an appropriate current-limiting resistor with a bare LED. Check the voltage/current requirements of your buzzer and sensor modules before connecting them.

## Required Arduino libraries

Install these libraries using Arduino IDE Library Manager:

- Adafruit GFX Library
- Adafruit SSD1306
- DHT sensor library (Adafruit)

The `WiFi`, `WebServer`, and `Wire` libraries are provided by the ESP32 Arduino board package.

## Wi-Fi configuration

Before uploading, edit these lines in `ESP32_Rain_System.ino`:

```cpp
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
```

Replace the placeholders with your own Wi-Fi/hotspot credentials **on your local copy only**. Do not commit real credentials to a public repository. If you have already exposed a real password publicly, change it.

## Upload and use

1. Open `ESP32_Rain_System.ino` in Arduino IDE.
2. Select the correct ESP32 board and COM port.
3. Install the required libraries listed above.
4. Set your Wi-Fi credentials locally.
5. Upload the sketch to the ESP32.
6. Open Serial Monitor at **115200 baud**.
7. Find the `ESP32 IP` / `OPEN THIS IP IN PHONE` address printed after Wi-Fi connects.
8. Open that IP address in a browser on a device connected to the same local Wi-Fi network.

## Rain threshold calibration

The sketch currently uses:

- `RAIN_ON_THRESHOLD = 2900`
- `RAIN_OFF_THRESHOLD = 3200`

These are starting values, not universal calibration values. Observe the raw ADC readings for your particular sensor in dry and wet conditions, then adjust the thresholds. The two-threshold arrangement provides hysteresis to reduce rapid switching near the threshold.

## Important notes and limitations

- The dashboard is served over local HTTP and is intended for use on a trusted local network.
- The `/control` endpoint has no authentication. Do not expose the ESP32 web server directly to the public internet or an untrusted network.
- Browser history is stored in that browser's `localStorage`; it is not uploaded to the ESP32.
- This project detects rain at the sensor. It does not independently forecast rain before it reaches the sensor.
- OLED dimensions/address and sensor thresholds may need adjustment for different hardware modules.

## License

No license has been selected yet. Unless a license is added, others do not automatically receive permission to reuse, modify, or distribute this code.
