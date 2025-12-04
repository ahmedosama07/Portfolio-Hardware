# ESP32 Vehicle Data Logger – Field OBD2 + GPS Recorder

> **Real-time CAN bus and GPS logger with automatic upload on return-to-home**  
> Standalone ESP32-based vehicle telemetry system using **ESP-IDF + Arduino Core**

This project implements a **field-deployable vehicle data logger** that captures both **OBD2 CAN data** and **GPS coordinates**, stores them to an **SD card**, and **automatically uploads** the session to a remote server when the vehicle returns within a defined **home radius**—or when a physical button is pressed.

---

## 📌 Overview

The system operates autonomously in the vehicle:

- **Monitors CAN bus** (500 kbps TWAI) for standard **OBD2 PIDs** (speed, RPM, load, etc.)
- **Reads GPS** via UART (TinyGPS++ compatible NMEA sentences)
- **Logs synchronized data** to **SD card** (`/carData.txt`)
- **Detects return-to-home** using geofencing (`HOME_LAT`, `HOME_LNG`, `HOME_RADIUS`)
- **Connects to Wi-Fi** and **uploads session** as JSON chunks on return
- **Deletes file after successful upload** and enters **deep sleep**

> Designed for unattended fleet monitoring, diagnostics, and trip analysis.

---

## 🧩 Key Features

| Feature | Description |
|--------|-------------|
| **CAN/OBD2 Monitoring** | Polls 5 key PIDs every ~1s: Speed, Load, MAF, RPM, Throttle |
| **GPS Logging** | Logs timestamped lat/lon/alt at 1 Hz |
| **SD Storage** | Uses HSPI bus for SD card; appends session data with delimiters (`&`) |
| **Home Geofencing** | Uses Haversine distance; triggers upload when within 50m of base |
| **Button Manual Upload** | GPIO23 = upload trigger (e.g., for immediate retrieval) |
| **Wi-Fi Auto-Connect** | Connects to predefined SSID on demand |
| **Chunked HTTP Upload** | Sends JSON payload in ≤1KB chunks to prevent memory overflow |
| **Session Management** | Each trip starts with `&` marker; supports multi-session files |
| **Deep Sleep After Upload** | Saves power after successful transmission |

---

## 🔌 Hardware Setup

| Function | ESP32 Pin | Notes |
|--------|-----------|-------|
| **CAN Bus** | TX: GPIO5<br>RX: GPIO4 | Requires external CAN transceiver (e.g., MCP2551) |
| **GPS Module** | TX: GPIO17<br>RX: GPIO16 | UART2 @ 9600 bps (TinyGPS++ compatible) |
| **SD Card** | MISO: GPIO12<br>MOSI: GPIO13<br>SCLK: GPIO14<br>CS: GPIO15 | HSPI bus |
| **Upload Button** | GPIO23 | Active-high, internal pull-up |
| **USB Debug** | UART0 | 115200 bps (for Serial monitor output) |

> ⚠️ **Power Note**: Designed for 12V automotive power with 5V/3.3V regulation.

---

## 📡 Communication Protocol

### SD Log Format
```
YYYY-MM-DD HH:MM:SS.LAT,LON,ALT,SPEED,LOAD,MAF,RPM,THROTTLE
```
Example:
```
2025-12-04 10:30:45,31.234567,29.987654,45.2,65,12.34,2100,45
```

### Upload JSON Schema
```json
{
  "session_id": "2025-12-04 10:30:45",
  "newTrip": true,
  "VIN": "TESTVIN123456789",
  "data": "2025-12-04 10:30:45,31.234567,..."
}
```

- `session_id`: First line of trip (extracted from `&` marker)
- `newTrip`: `true` for first chunk of a trip
- `data`: Newline-delimited CSV records

---

## ⚙️ Configuration (Edit in `main.cpp`)

```cpp
// Home geofence
#define HOME_LAT 31.234337
#define HOME_LNG 29.969751
#define HOME_RADIUS 50.0 // meters

// Wi-Fi
#define WIFI_SSID "SSID"
#define WIFI_PASSWORD "PASSWORD"

// Server
#define SERVER_URL "http://SERVER_IP:5000/upload"

// Vehicle ID
static String vin = "TESTVIN123456789";
```

> Modify these constants before flashing.

---

## 📈 OBD2 PIDs Monitored

| PID | Description | Unit | Formula |
|-----|-------------|------|--------|
| `0x0D` | Vehicle Speed | km/h | raw byte |
| `0x04` | Engine Load | % | `raw / 2.55` |
| `0x10` | MAF Air Flow | g/s | `(MSB*256 + LSB) / 100` |
| `0x0C` | Engine RPM | RPM | `(MSB*256 + LSB) / 4` |
| `0x11` | Throttle Position | % | `(raw * 100) / 255` |

> All values are extracted from standard **OBD2 response ID `0x7E8`**.

---

## 🛠️ Build & Flash

### Requirements
- ESP-IDF ≥ v5.0
- Arduino Core for ESP32 installed as component
- `TinyGPSPlus` library added via `idf_component.yml`

### Build
```sh
idf.py set-target esp32
idf.py build
idf.py flash monitor
```

> The app uses **Arduino Core** for SD + GPS libraries but runs under **ESP-IDF task model**.

---

## 📂 Project Structure

```
main/
├── main.cpp          # Main application logic
├── CMakeLists.txt    # Links Arduino + ESP-IDF components
└── idf_component.yml # Declares dependency on Arduino
CMakeLists.txt        # Root CMake
sdkconfig             # ESP-IDF configuration (Wi-Fi, Flash, etc.)
```

---

## 🔁 Workflow

1. **Power On** → Initialize CAN, GPS, SD, Wi-Fi
2. **Every 1s**:
   - Read GPS
   - Send OBD2 requests
   - Drain CAN RX queue
   - Append latest CAN+GPS to SD
3. **On Return Home** (or button press):
   - Connect to Wi-Fi
   - Upload entire file in JSON chunks
   - On success: delete file + deep sleep
4. **On Failure**: retain file for next attempt

---

## 🚨 Error Handling

- **CAN Bus-off**: auto-recovery initiated
- **RX Queue Overflow**: messages drained + warning logged
- **SD Write Fail**: error printed to UART
- **HTTP Upload Fail**: file retained; next return will retry
