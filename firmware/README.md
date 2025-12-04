# ESP32 HIL Emulator – Hardware-in-the-Loop Platform

> **Hardware-in-the-Loop (HIL) Emulation Framework for ESP32 using ESP-IDF**

This project provides a versatile **Hardware-in-the-Loop (HIL)** emulator built on the **ESP32** microcontroller and the **Espressif IoT Development Framework (ESP-IDF)**. It enables developers to simulate real-world peripheral devices—including **CAN (TWAI)**, **UART**, **I²C**, **SPI**, **GPIO**, **GPS**, **IMU**, and **SD card** interfaces—via a PC-hosted control interface using a simple **JSON-over-UART** protocol.

---

## 📌 Overview

The HIL Emulator allows a host PC (e.g., a test automation tool or GUI) to:

- **Control** digital and analog signals via GPIO
- **Transmit and receive** TWAI/CAN frames
- **Emulate UART** devices (e.g., GPS modules) and proxy real data
- **Simulate I²C slave devices** (e.g., IMU sensors like MPU6050)
- **Emulate SPI slaves** (e.g., SD cards)
- **Define and run time-based scenarios** with device actions
- **Log and monitor** all interactions in real time

All communication between the host PC and the ESP32 occurs via **UART0 at 115200 baud**, using **JSON messages** framed with STX (`\x02`) and ETX (`\x03`) control characters.

---

## 🧩 Key Components

| Component | Description |
|----------|-------------|
| `comm_manager` | Handles JSON command parsing and response framing over USB-UART |
| `twai_manager` | TWAI (CAN bus) driver with configurable bitrate and TX/RX support |
| `uart_manager` | Multi-instance UART manager with configurable pins, baud rate, and callbacks |
| `i2c_manager` | Supports both **I²C master transactions** and **I²C slave emulation** |
| `spi_manager` | Supports **SPI master** mode and **SPI slave** emulation |
| `gpio_manager` | Simple GPIO input/output control |
| `gps_proxy` | UART-based proxy/emulator for NMEA-compatible GPS modules |
| `imu_proxy` | I²C-based IMU emulator (defaults to MPU6050 address) |
| `sd_proxy` | SPI-based SD card command emulator |
| `logger` | Real-time logging system using FreeRTOS queues |
| `common_types.h` | Shared structures for frames, events, logs, and configuration |

---

## 📡 Communication Protocol

All commands and responses are sent over **UART0** using the following framing:

```
<STX><JSON string><ETX>\n
```

- **STX** = `0x02`
- **ETX** = `0x03`

### Example: Request Device Status
```json
{"cmd": "get_status"}
```

### Example: Response
```json
{"status":"ok","version":"1.0.0","free_heap":123456}
```

### Command Reference

| Command | Description | Parameters |
|--------|-------------|------------|
| `get_status` | Get system status | — |
| `gpio_set` | Set GPIO output | `pin`, `state` |
| `gpio_get` | Read GPIO input | `pin` |
| `uart_configure` | Configure UART | `uart_num`, `baud_rate`, `[data_bits, stop_bits, parity, tx_pin, rx_pin]` |
| `uart_write` | Send UART data | `uart_num`, `data: []` |
| `twai_send` | Send CAN frame | `id`, `data: []` |
| `i2c_transaction` | Master I²C write/read | `device_id`, `address`, `[write_data]`, `[read_length]` |
| `spi_transaction` | SPI master transaction | `device_id`, `tx_data: []`, `rx_length` |
| `gps_start` / `gps_stop` | Control GPS proxy | — |
| `gps_proxy_send` | Inject NMEA sentence | `nmea` |
| `imu_set_data` | Set IMU response data | `data: []` |

> *Note: All array parameters are JSON arrays of integers (e.g., `[72, 101, 108, 108, 111]`)*

---

## 🛠️ Supported Emulation Devices

### GPS Proxy (`gps_proxy`)
- Acts as a UART bridge (default: **UART2, 9600 baud**, pins 16/17)
- Forwards raw GPS bytes to host as hex-encoded JSON
- Accepts injected NMEA sentences from host

### IMU Emulator (`imu_proxy`)
- Emulates I²C slave at **0x68 (MPU6050 default)**
- Configurable I²C port, address, and clock speed
- Host can update internal 6-byte sensor data (e.g., accel/gyro)

### SD Card Proxy (`sd_proxy`)
- Emulates SPI slave SD card
- Parses and reports SD commands (CMD0, CMD8, CMD17, etc.)
- Configurable CS pin and SPI bus

---

---

## 🔧 Build & Flash Instructions

### Prerequisites
- ESP-IDF v4.1 or newer
- Python 3.7+
- `idf.py` installed and configured

### Steps
```sh
# Set target (optional)
idf.py set-target esp32

# Build and flash
idf.py build flash monitor
```

> The device will auto-initialize all managers and await commands on **UART0 (pins 1/TX, 3/RX)**.

---

## 📂 Directory Structure

```
├── main/
│   ├── CMakeLists.txt
│   ├── main.c                 # Entry point; initializes all modules
│   ├── comm_manager.c/h       # JSON command processor
│   ├── uart_manager.c/h       # UART abstraction
│   ├── twai_manager.c/h       # CAN/TWAI interface
│   ├── i2c_manager.c/h        # I²C master/slave
│   ├── spi_manager.c/h        # SPI master/slave
│   ├── gpio_manager.c/h       # GPIO control
│   ├── gps_proxy.c/h          # GPS UART emulator
│   ├── imu_proxy.c/h          # I²C IMU emulator
│   ├── sd_proxy.c/h           # SPI SD card emulator
│   ├── logger.c/h             # Logging system
│   └── common_types.h         # Shared structs and enums
├── CMakeLists.txt
└── sdkconfig                  # ESP-IDF configuration
```

---

## 📈 Monitoring & Debugging

- All interaction data (UART, I²C, SPI, CAN, GPIO) is **forwarded to the host** as JSON.
- The system logs **free heap** every 5 seconds.
- Use a **terminal emulator** (e.g., `idf.py monitor`) or custom PC GUI to send commands.
- Enable verbose logging in `menuconfig` if needed (currently suppressed to avoid JSON corruption).
