
1. **ESP32 HIL Emulator** – Full-featured **Hardware-in-the-Loop** test platform that emulates GPS, IMU, CAN/OBD2, SD card, UART, I²C, and SPI peripherals  
2. **Field Vehicle Logger** – Standalone **OBD2 + GPS data recorder** with geofenced Wi-Fi auto-upload  
3. **HIL Control GUI** – **Electron + React** desktop application for real-time device control, scenario authoring, and protocol monitoring  

All systems are built on **ESP-IDF**, include **PCB designs** (Eagle), and communicate via a consistent **JSON-over-UART** protocol.

---

## 🧩 System Overview

| Subsystem | Purpose | Key Interfaces |
|----------|--------|----------------|
| **HIL Emulator (Firmware)** | Emulate real-world sensors/ECUs for bench testing | CAN (TWAI), UART (GPS), I²C (IMU), SPI (SD), GPIO |
| **Field Logger (Firmware)** | Record real vehicle trips & auto-upload on return-to-base | OBD2 (CAN), GPS (UART), SD (SPI), Wi-Fi |
| **HIL GUI (Host)** | Control, visualize, and automate HIL scenarios | Serial (USB-UART), JSON protocol, OBD2 emulator |
| **PCB Designs** | Custom carrier boards for both use cases | Headers for all buses, CAN transceiver, SD slot, GPS/IMU breakout |

---

## 🗂️ Repository Structure

```
├── firmware/               # ESP32 HIL Emulator (ESP-IDF)
│   ├── main/
│   ├── CMakeLists.txt
│   └── README.md
├── vehicle_logger/         # Field Data Logger (ESP-IDF + Arduino Core)
│   ├── main/
│   ├── CMakeLists.txt
│   └── README.md
├── gui/                    # Host Control Application (Electron + React)
│   ├── src/
│   ├── electron/
│   ├── package.json
│   └── README.md
├── HIL/                    # HIL Emulator PCB (Eagle)
│   ├── HIL.sch
│   ├── HIL.brd
│   └── eagle.epf
├── OBD2-scanner/     # Logger PCB (Eagle)
│   ├── OBD2.sch
│   ├── OBD2.brd
│   └── eagle.epf
└── README.md               # This file
```

---

## 🔌 Hardware Capabilities

### HIL Emulator Board
- ESP32-WROOM-32 module
- Isolated CAN transceiver (MCP2551 compatible)
- Breakout headers for:
  - TWAI (CAN)
  - UART x3 (GPS, debug, proxy)
  - I²C (IMU, sensors)
  - SPI (SD card, devices)
  - GPIO (16+ configurable pins)
- USB-UART for host control
- 3.3V/5V power rails

### Vehicle Logger Board
- ESP32-WROOM-32
- OBD2 connector (SAE J1962)
- Built-in CAN transceiver
- GPS UART port
- MicroSD card slot
- Manual upload button
- Automotive-grade power input (9–16V)

> 📐 **All PCBs include 3D models** for mechanical validation in Eagle (`*.package3d`).

---

## 🌐 Unified Protocol

Both firmware projects use the same **framed JSON protocol** over UART:

```
\x02{"cmd": "...", "params": {...}}\x03\n
```

This enables:
- Shared host GUI for both devices
- Consistent logging and debugging
- Easy protocol extension

---

## 🚀 Getting Started

### 1. Build HIL Emulator
```sh
cd firmware
idf.py build flash monitor
```

### 2. Build Field Logger
```sh
cd vehicle_logger
idf.py build flash monitor
```

### 3. Run Control GUI
```sh
cd gui
npm install
npm run dev
```

### 4. View PCBs
Open `HIL/HIL.sch` or `OBD2-scanner/OBD2.sch` in **Eagle 9.6+**

---

## 🧪 Use Cases

- **ECU Validation**: Emulate entire vehicle network on the bench
- **Fleet Telemetry**: Deploy loggers to capture real-world OBD2 + GPS
- **OBD2 Scanner Dev**: Test diagnostic tools against virtual vehicles
