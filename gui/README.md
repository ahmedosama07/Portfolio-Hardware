# ESP32 HIL Emulator – Host GUI

> **Hardware-in-the-Loop Emulation Control Suite (Electron + React)**  
> Companion desktop application for the ESP32 HIL Emulator firmware

This Electron/React-based desktop application provides a **graphical user interface** to control, configure, and monitor the **ESP32 HIL Emulator** firmware over USB-UART. It enables real-time device emulation, scenario authoring, protocol monitoring, and hardware interaction—all from a single intuitive interface.

---

## 🖥️ Features

- **🔌 Serial Connection Manager**: Auto-detect and connect to ESP32 over USB-UART (115200 baud)
- **🚦 Scenario Editor**: Create, load, and run time-based test scenarios (JSON-driven)
- **📍 GPS Emulation**:
  - Manual position/speed/course control
  - NMEA sentence generator
  - Interactive map path editor with waypoint sequencing
- **🧭 IMU Emulation**:
  - 3D visual orientation control using Three.js
  - Real-time accelerometer/gyroscope data mapping
- **📡 CAN/TWAI (Controller Area Network)**:
  - Send/receive CAN frames
  - Rule-based auto-responses
  - Full **OBD2 emulator** with support for:
    - Modes 01–0A
    - Real-time PID control (RPM, speed, coolant temp, etc.)
    - Diagnostic Trouble Code (DTC) management
- **⚡ GPIO Control**: Toggle and read ESP32 GPIO pins
- **💾 SD Card Emulator**: Simulate files and directory structure over SPI
- **📊 Protocol Monitor**: Live stream of UART, I²C, SPI, and CAN traffic
- **🧪 Device Override System**: Switch between *manual*, *scenario*, *auto*, or *disabled* modes per device

---

## 🧩 Architecture Overview

```
Host PC (GUI) ──[JSON over UART]──▶ ESP32 (Firmware)
        ▲                             │
        │                             ├── TWAI (CAN)
        │                             ├── GPS (UART2)
        │                             ├── IMU (I²C)
        │                             ├── SD Card (SPI)
        │                             └── GPIO
```

The GUI uses **Electron** for cross-platform desktop support (Windows, macOS, Linux) and **React** for a responsive, component-driven UI. Communication with the ESP32 follows the same **STX/ETX-framed JSON** protocol defined in the firmware.

---

## 📦 Installation

### Prerequisites
- Node.js ≥ v18
- npm or yarn
- ESP32 HIL firmware flashed and running

### Build & Run (Development)
```sh
# Install dependencies
npm install

# Start Electron + React dev server
npm run dev
```

### Build Standalone App
```sh
# Build for current platform
npm run build

# Executables appear in /dist/
```

---

## 🎛️ User Guide

### 1. **Connect to ESP32**
- Open **Connection Panel**
- Select COM port (auto-detected)
- Click **Connect**

### 2. **Control Devices**
- Use **GPS tab** to set location or draw paths on the map
- Use **IMU tab** to rotate 3D model and send sensor data
- Use **CAN tab** to send frames or enable OBD2 mode
- Use **GPIO tab** to toggle outputs or read inputs

### 3. **Run Scenarios**
- Switch to **Scenario tab**
- Define devices and events in JSON or via UI
- Click **Load Scenario** → **Start**

### 4. **Monitor Traffic**
- All low-level protocol data appears in real time under each device tab
- Raw logs stream to console and can be captured for analysis

---

## 📂 Project Structure

```
electron/
  ├── main.js        # Electron main process (serial handling)
  └── preload.js     # Secure IPC bridge
src/
  ├── components/    # React UI components
  │   ├── CanViewer.js
  │   ├── GpsControl.js
  │   ├── ImuWidget.js
  │   ├── MapEditor.js
  │   ├── ScenarioEditor.js
  │   └── ...
  ├── devices/
  │   └── GpsEmulator.js  # NMEA sentence generator
  └── App.js         # Main app layout and routing
```

---

## 🔄 Supported Protocols & Devices

| Device      | Protocol | Emulation Mode           |
|-------------|----------|--------------------------|
| GPS         | UART     | NMEA (GGA, RMC, GSA, GSV, VTG) |
| IMU         | I²C      | MPU6050-compatible register map |
| CAN Bus     | TWAI     | Standard/Extended frames + OBD2 |
| SD Card     | SPI      | CMD0/CMD8/CMD17/CMD24 (basic) |
| GPIO        | Digital  | Input/Output control     |

---

## 🔒 Security & Safety

- All serial communication is **framed and validated** (STX/ETX + JSON parsing)
- Electron **context isolation** and **preload scripts** prevent remote code execution
- GPIO/CAN/SPI actions require **explicit user initiation**

---

## 🛠️ Development Notes

- **Serial Protocol**: All messages use `\x02{JSON}\x03\n` framing
- **OBD2 Emulation**: Responds to requests on **0x7DF** with replies on **0x7E8**
- **Map Editor**: Uses **OpenStreetMap + Leaflet.js**; waypoints export to JSON
- **IMU Visualization**: Powered by **@react-three/fiber** and **drei**
