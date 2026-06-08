# codeholder

# LoRa Telemetry System — Transmitter & Ground Station

A two-node LoRa telemetry system built on the **Heltec ESP32-S3** platform.  
The transmitter (`tx_finalcode.ino`) bridges UART data from an STM32 microcontroller to a LoRa radio link. The ground station (`Groundstation_RF.ino`) receives those packets, parses the telemetry fields, and prints a structured report to Serial.

---

## Hardware

| Role | Board | Radio |
|---|---|---|
| Transmitter | ESP32-S3 Dev Module | SX1262 (external, wired via SPI) |
| Ground Station | ESP32-S3 Dev Module | SX1262 (external, wired via SPI) |

The transmitter also connects to an **STM32** via UART2 (RX: GPIO 45, TX: GPIO 46) to receive sensor data.

---

## Required Library

Install via Arduino Library Manager or PlatformIO:

| Library | Version tested | Notes |
|---|---|---|
| [RadioLib](https://github.com/jgromes/RadioLib) | ≥ 6.x | Handles SX1262 transmit/receive |

> **Note:** The standard `WiFi.h`, `esp_bt.h`, `SPI.h`, and `Arduino.h` are all bundled with the Espressif ESP32 Arduino core. No extra installation needed for those.

### Board Package

In Arduino IDE, add this URL under **File → Preferences → Additional Board Manager URLs**:

```
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
```

Then install **esp32 by Espressif Systems** from the Board Manager. Select **ESP32S3 Dev Module** as your target board.

---

## LoRa Radio Configuration

Both nodes **must be configured identically** or they will not communicate.

| Parameter | Value |
|---|---|
| Frequency | 915.0 MHz |
| Bandwidth | 250.0 kHz |
| Spreading Factor | 9 |
| Coding Rate | 7 |
| Sync Word | `0x12` (private network) |
| Output Power | 22 dBm |
| Preamble Length | 12 |
| CRC | Disabled |

> 915 MHz is the ISM band used in the US/Australia/Brazil. Change the frequency to **868 MHz** for EU or **433 MHz** for other regions, and update both sketches accordingly.

---

## How It Works

### Transmitter (`tx_finalcode.ino`)

1. On boot, WiFi and Bluetooth are fully disabled to reduce noise and power draw.
2. UART2 is opened at 115200 baud to listen to the STM32.
3. Incoming bytes from the STM32 are buffered character by character. A newline (`\n`) is treated as the packet delimiter.
4. Once a complete line arrives, it is immediately forwarded as-is via `radio.transmit()` — a blocking call that waits until the radio finishes sending.

The transmitter does no parsing. It is a transparent UART-to-LoRa bridge.

### Ground Station (`Groundstation_RF.ino`)

1. On boot, WiFi and Bluetooth are disabled the same way.
2. The radio sits in blocking `radio.receive()`, waiting for a packet.
3. When a packet arrives it is fed to `parsePacket()`, which splits the payload on commas and looks for `key:value` tokens.
4. Each recognized key updates its corresponding field in a persistent `TelemetryFrame` struct. Fields not present in the current packet **retain their last-known value** (held/stale logic).
5. `printFrame()` reports how many of the 12 fields were fresh in this packet vs. held over, then dumps all values as CSV to Serial.
6. RSSI and SNR are printed after each packet for link quality monitoring.

### Telemetry Packet Format

The STM32 formats packets using `snprintf` and sends them over UART2 as a comma-separated string terminated with `\r\n`. The format string is:

```
c%s,s%d,f%d,m%lu,p%ld,t%d,a%ld,x%d,y%d,z%d,u%d,v%d,w%d,i%d\r\n
```

| Position | Prefix | Field | Description |
|---|---|---|---|
| 1 | `c` | `callsign` | 6-character callsign string |
| 2 | `s` | `Velocity` | Velocity (int) |
| 3 | `f` | `FlightState` | Flight state flag (int) |
| 4 | `m` | `timestamp` | Mission timestamp (unsigned long, ms) |
| 5 | `p` | `pressure_pa / 100` | Pressure in hPa (divided by 100 before sending) |
| 6 | `t` | `temperature_c` | Temperature in °C (cast to int) |
| 7 | `a` | `altitude_m` | Altitude in m (cast to long) |
| 8 | `x` | `imu1` | IMU field 1 |
| 9 | `y` | `imu2` | IMU field 2 |
| 10 | `z` | `imu3` | IMU field 3 |
| 11 | `u` | `imu4` | IMU field 4 |
| 12 | `v` | `imu5` | IMU field 5 |
| 13 | `w` | `imu6` | IMU field 6 |
| 14 | `i` | `imu_temp_c` | IMU temperature (cast to int) |

Example packet:
```
c6char6,s256,f1,m12345,p1013,t28,a105,x1000,y2000,z3000,u4000,v5000,w6000,i31
```

The packet is only transmitted when `snprintf` returns `len > 0`, via `HAL_UART_Transmit(&huart2, ...)`.

> **Heads-up:** The current `Groundstation_RF.ino` uses a `key:value` parser that will **not** match this `prefix+value` positional format. The ground station parser needs to be updated to strip the single-character prefix and parse by position rather than by key name.

---

## Serial Monitor Output (Ground Station)

Connect at **115200 baud**. Example output:

```
[Raw Packet]: ts:12345,pa:101325,tc:28.50,...
[Check] Fresh: 12/12 | Held: 0/12
[STATUS]: SUCCESS - All 12 fields received
12345,101325,28.50,105.20,1.00,0.012,-0.003,9.810,0.0010,0.0005,-0.0002,31.50
[Signal Link]: RSSI = -67 dBm | SNR = 8.25 dB
```

---

## Notes & Gotchas

- **Blocking transmit/receive:** Both sketches use blocking RadioLib calls (`transmit()` / `receive()`). The transmitter cannot miss incoming UART bytes while the radio is busy sending. If the STM32 sends data faster than the LoRa air-time allows, consider adding a queue or switching to async RadioLib callbacks.
- **CRC is disabled** on both ends. RadioLib may still report `RADIOLIB_ERR_CRC_MISMATCH` for other protocol reasons — the ground station drops those packets and logs a warning.
- **RX timeout** (`RADIOLIB_ERR_RX_TIMEOUT`) is silently ignored — this is normal idle behavior.
- **Sync word `0x12`** identifies this as a private LoRa network. Change it if you are operating near other LoRa devices.
