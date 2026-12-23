# CAN-Bus-Load-Monitoro CAN Bus Monitor — Two-Node GLCD System (ST7920 + MCP2515)

![Platform](https://img.shields.io/badge/Platform-Arduino%20Mega%202560-00979D?logo=arduino) ![Protocol](https://img.shields.io/badge/Protocol-CAN%20Bus%20(500%20kbps)-007EC6) ![Controller](https://img.shields.io/badge/Controller-MCP2515%20(16%20MHz)-E05D44) ![Display](https://img.shields.io/badge/Display-ST7920%20128x64%20GLCD-green)

---

## 📌 Overview

This project implements a **two-node CAN Bus monitoring and bidirectional communication system** using **Arduino Mega 2560** boards, **MCP2515 CAN controllers** (16 MHz crystal, 500 kbps), and **ST7920 128×64 graphical LCDs** driven via the `U8g2` library. Each node exchanges periodic **heartbeat frames**, transmits debounced **32-bit push-button press counts**, detects communication timeouts/TX errors, and calculates real-time **CAN bus load (%)** every second.

---

## ✨ Features

* **Bidirectional Two-Node CAN Bus:** Operates at **500 kbps** using `MCP2515` (`16 MHz` crystal) in normal mode.
* **Heartbeat & Timeout Fault Detection:** Each node sends a 1-byte heartbeat every `100 ms`. If no peer frame arrives within `2500 ms`, the LCD flags `COMMUNICATION FAULT`.
* **Debounced 32-Bit Button Counters:** Push-button presses (`50 ms` debounce) increment a `uint32_t` local counter and transmit it as a 4-byte big-endian CAN payload with automatic pending retry on TX failure.
* **Real-Time CAN Bus Load Calculation:** Estimates frame bit lengths (including overhead and worst-case bit-stuffing approximation) and computes live bus utilization (%) every `1000 ms`, printing measured bits and percentage to the Serial Monitor (`9600 baud`).
* **ST7920 128×64 Graphical LCD UI (with Float Fix):** Refreshes every `250 ms` using `dtostrf()` to accurately render floating-point bus load values on AVR/Arduino Mega (avoiding `snprintf("%f")` limitations), alongside local/remote counts and link status (`COMMUNICATION OK`, `CAN TX ERROR`, or `COMMUNICATION FAULT`).

---

## 🛠️ Hardware Requirements

| Sr. No. | Component | Quantity | Function |
| :---: | :--- | :---: | :--- |
| 1 | Arduino Mega 2560 | 2 | Main microcontroller for Node 1 and Node 2 |
| 2 | MCP2515 CAN Bus Module (16 MHz crystal) | 2 | SPI-to-CAN controller & transceiver |
| 3 | ST7920 128×64 Graphical LCD | 2 | Real-time monitoring display (software SPI) |
| 4 | Push Button | 2 | Increments local node counter (`INPUT_PULLUP`) |
| 5 | 120Ω Termination Resistor | 2 | Terminates both ends of the CAN bus |
| 6 | Jumper Wires & Breadboard | As required | Circuit connections |
| 7 | USB Cables / 5V Power Supply | 2 | Power & Serial Monitor debugging |

---

## 🔌 Circuit Connections

### Arduino Mega 2560 ↔ MCP2515 (Node 1 & Node 2)

| MCP2515 Pin | Arduino Mega 2560 Pin | Description |
| :--- | :--- | :--- |
| `VCC` | `5V` | Module power supply |
| `GND` | `GND` | Common ground |
| `CS` | `Pin 53` | SPI Chip Select (`CAN_CS`) |
| `SCK` | `Pin 52` | Hardware SPI Clock |
| `SI` (MOSI) | `Pin 51` | Hardware SPI MOSI |
| `SO` (MISO) | `Pin 50` | Hardware SPI MISO |

### Arduino Mega 2560 ↔ ST7920 128×64 GLCD (Software SPI)

| LCD Pin / Signal | Arduino Mega 2560 Pin | U8g2 Constructor Parameter |
| :--- | :--- | :--- |
| `E` (CLK / SCK) | `Pin 13` | `clock` |
| `R/W` (DATA / MOSI) | `Pin 11` | `data` |
| `RS` (CS) | `Pin 10` | `cs` |
| `RST` | `Pin 8` | `reset` |

### Push Button & CAN Bus

| Connection | Pin / Terminal | Notes |
| :--- | :--- | :--- |
| Push Button | `Pin 3` and `GND` | Uses internal pull-up (`INPUT_PULLUP`), active `LOW` |
| CAN High | `CAN_H` ↔ `CAN_H` | Connect across both MCP2515 modules |
| CAN Low | `CAN_L` ↔ `CAN_L` | Connect across both MCP2515 modules |
| Common Ground | `GND` ↔ `GND` | Shared reference between both nodes |

> **Important:** Make sure both MCP2515 modules use a **16 MHz crystal** (`#define MCP_CLOCK MCP_16MHZ`) and have **120Ω termination** at both ends of the bus. If your module uses an 8 MHz crystal, change `MCP_16MHZ` to `MCP_8MHZ` in both sketches.

---

## 📡 CAN Frame & ID Map

| Parameter | Node 1 | Node 2 |
| :--- | :---: | :---: |
| Node ID | `1` | `2` |
| Heartbeat TX ID (`MY_HEARTBEAT`, DLC = `1`) | `0x101` | `0x102` |
| Heartbeat RX ID (`PEER_HEARTBEAT`, DLC ≥ `1`) | `0x102` | `0x101` |
| Button Count TX ID (`MY_BUTTON_ID`, DLC = `4`) | `0x201` | `0x202` |
| Button Count RX ID (`PEER_BUTTON_ID`, DLC = `4`) | `0x202` | `0x201` |
| CAN Bitrate | `500 kbps` | `500 kbps` |
| Heartbeat Interval | `100 ms` | `100 ms` |
| Fault Timeout | `2500 ms` | `2500 ms` |
| Button Debounce | `50 ms` | `50 ms` |
| LCD Refresh Interval | `250 ms` | `250 ms` |

### 4-Byte Button Count Payload Format (Big-Endian)

| Byte Index | Value |
| :---: | :--- |
| `data[0]` | `(count >> 24) & 0xFF` |
| `data[1]` | `(count >> 16) & 0xFF` |
| `data[2]` | `(count >> 8) & 0xFF` |
| `data[3]` | `count & 0xFF` |

### Bus Load Formula

For each transmitted or received frame, the code estimates the total bits including stuffing:

```text
frameBits = 47 + (8 * dlc) + ((33 + 8 * dlc) / 4)
busLoad (%) = (measuredBits * 100000.0) / (CAN_BITRATE * elapsed_ms)
```

---

## 🔧 Floating-Point GLCD Fix (`dtostrf` vs `snprintf`)

On Arduino Mega (AVR architecture), `snprintf()` does not support `%f` formatting by default, which causes the GLCD to display `0.00%` or `?` even when `busLoad` is calculated correctly.

### Updated `updateLCD()` Function (for both nodes)

```cpp
void updateLCD() {

  char localText[22];
  char remoteText[22];
  char loadText[22];
  char loadValue[12];

  // Local button count
  snprintf(localText, sizeof(localText),
           "NODE %d COUNT: %lu",
           NODE_ID,
           (unsigned long)(NODE_ID == 1 ? node1Count : node2Count));

  // Remote button count
  snprintf(remoteText, sizeof(remoteText),
           "REMOTE COUNT: %lu",
           (unsigned long)(NODE_ID == 1 ? node2Count : node1Count));

  // Convert floating-point bus load into text
  dtostrf(busLoad, 5, 2, loadValue);

  // Create bus load string
  snprintf(loadText, sizeof(loadText),
           "BUS LOAD: %s%%", loadValue);

  // Draw LCD
  lcd.clearBuffer();

  lcd.setFont(u8g2_font_5x8_tf);

  lcd.drawStr(25, 8, "CAN BUS MONITOR");
  lcd.drawHLine(0, 11, 128);

  lcd.drawStr(0, 21, localText);
  lcd.drawStr(0, 31, remoteText);
  lcd.drawStr(0, 41, loadText);

  lcd.drawHLine(0, 46, 128);

  if (canFault) {
    lcd.drawStr(0, 57, "COMMUNICATION FAULT");
  }
  else if (sendFault) {
    lcd.drawStr(0, 57, "CAN TX ERROR");
  }
  else {
    lcd.drawStr(0, 57, "COMMUNICATION OK");
  }

  lcd.sendBuffer();
}
```

### Checklist Before Uploading
* Keep `busLoad` as a global floating-point variable (`float busLoad = 0.0;`).
* Ensure `updateBusLoad()` runs **before** `updateLCD()` in `loop()`.
* Upload the modified code to **both** Arduino Mega boards. No changes are needed for CAN wiring, MCP2515 configuration, or heartbeat interval.

---

## 💻 Software Requirements

* **Arduino IDE** (v2.x recommended)
* **Required Libraries:**
  * `SPI.h` (built-in)
  * `mcp2515.h` (`autowp/arduino-mcp2515`)
  * `U8g2lib.h` (`olikraus/U8g2`)

---

## 🖥️ Expected GLCD & Serial Output

### ST7920 128×64 GLCD Layout (Illustrative Node 1 Output)

```text
   CAN BUS MONITOR
------------------------
NODE 1 COUNT: 5
REMOTE COUNT: 3
BUS LOAD:  2.60%
------------------------
COMMUNICATION OK
```

Status messages shown at the bottom of the screen:
* `COMMUNICATION OK` — Receiving peer frames within `2500 ms` and no TX errors.
* `CAN TX ERROR` — Failed to transmit a heartbeat or pending button count frame.
* `COMMUNICATION FAULT` — No valid peer heartbeat or button frame received within `2500 ms`.

### Serial Monitor Output (`9600 baud`)

```text
NODE 1 READY
Node 1 Measured bits: 1300
Node 1 Bus Load: 0.2600%
```

---

## 📂 Suggested Repository Structure

```text
arduino-can-bus-glcd-monitor/
├── node1_can_monitor/
│   └── node1_can_monitor.ino    # Node 1 firmware (ID 0x101 / 0x201)
├── node2_can_monitor/
│   └── node2_can_monitor.ino    # Node 2 firmware (ID 0x102 / 0x202)
├── docs/
│   ├── wiring_diagram.png       # Arduino Mega + MCP2515 + ST7920 schematic
│   └── glcd_demo.jpg            # Hardware setup photo
└── README.md
```

---

## 🚀 How to Run

1. Install **Arduino IDE** and install `autowp-mcp2515` (`mcp2515.h`) and `U8g2` (`U8g2lib.h`) from the Library Manager.
2. Wire both **Arduino Mega 2560** boards to their **MCP2515** modules, **ST7920** GLCDs, and push buttons (`Pin 3` to `GND`).
3. Connect `CAN_H` to `CAN_H`, `CAN_L` to `CAN_L`, and `GND` to `GND`, with **120Ω termination** on both ends.
4. Upload `node1_can_monitor.ino` to Node 1 and `node2_can_monitor.ino` to Node 2.
5. Power both nodes. Both LCDs will briefly display `NODE X STARTING`, then switch to the `CAN BUS MONITOR` screen.
6. Press the push button on either node to see the local and remote counters update in real time.
7. Open the Serial Monitor at **9600 baud** to inspect measured frame bits and live bus load percentage.
8. Briefly disconnect `CAN_H` or `CAN_L` to verify `COMMUNICATION FAULT` triggers after `2.5 seconds`.

---

## 📄 License

This project is open-source and intended for educational and academic use.
