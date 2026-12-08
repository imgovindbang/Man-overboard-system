# Man Overboard (MOB) Detection and Emergency Alert System

An ESP32-based wearable safety prototype that detects potential man overboard incidents using motion and water-contact sensing and transmits emergency alerts to a bridge-side receiver through point-to-point LoRa communication.

Developed as a college mini-project using Embedded C, ESP-IDF v5.5.5 and FreeRTOS.

## Overview

The system consists of two independent ESP32 units: a wearable transmitter and a bridge receiver. The wearable monitors acceleration and water contact to identify a potential fall into water. When both conditions are satisfied, a 10-second confirmation period begins. If water detection persists, the wearable transmits an emergency message to the bridge.

The bridge validates incoming packets and activates an audible buzzer, a visual LED indicator and an SSD1306 OLED emergency display. Direct LoRa communication eliminates the need for an internet connection, cellular network or LoRaWAN gateway.

## Features

- Automatic fall detection using an MPU6050 accelerometer.
- Analog water-contact detection using the ESP32 ADC.
- Dual-sensor verification and a 10-second confirmation period.
- Point-to-point wireless communication using SX1278 Ra-01 modules.
- Wearable identification in emergency packets.
- Periodic emergency retransmission.
- Bridge-side OLED, buzzer and LED alerts.
- Manual BOOT-button activation and clearance in the communication test firmware.
- Register-level MPU6050 and SX1278 drivers using native ESP-IDF peripheral APIs.

## System Architecture
```mermaid
flowchart TD
    subgraph W[Wearable transmitter]
        A[MPU6050] -->|I2C| C[ESP32]
        B[Water sensor] -->|ADC| C
        C --> D[Fall and water verification]
        D --> E[10-second confirmation]
        E -->|SPI| F[SX1278 LoRa TX]
    end
    subgraph R[Bridge receiver]
        G[SX1278 LoRa RX] -->|SPI| H[ESP32]
        H -->|I2C| I[SSD1306 OLED]
        H -->|GPIO 25| J[Buzzer driver]
        H -->|GPIO 26| K[LED]
    end
    F -->|433 MHz LoRa| G
```

## Hardware Requirements

| Component | Quantity | Purpose |
| --- | ---: | --- |
| ESP32-WROOM-32 development board | 2 | Wearable and bridge controllers |
| MPU6050 | 1 | Motion sensing |
| Analog water level detection sensor | 1 | Water-contact sensing |
| SX1278 Ra-01 433 MHz LoRa module | 2 | Wireless transmission and reception |
| 433 MHz antenna | 2 | Radio communication |
| SSD1306 128 x 64 I2C OLED | 1 | Bridge status display |
| Active buzzer and suitable driver | 1 | Audible warning |
| LED and 330 ohm resistor | 1 set | Visual warning |
| Regulated power supplies, wires and mounting hardware | As required | Power and assembly |

## Hardware Connections

### Wearable Unit

| Module | Pin | ESP32 connection |
| --- | --- | --- |
| MPU6050 | VCC | 3.3 V |
| MPU6050 | GND | GND |
| MPU6050 | SDA | GPIO 21 |
| MPU6050 | SCL | GPIO 22 |
| MPU6050 | AD0 | GND (address 0x68) |
| Water sensor | VCC | 3.3 V |
| Water sensor | GND | GND |
| Water sensor | Signal | GPIO 34 (ADC1 channel 6) |
| BOOT button (onboard) | Active-low input | GPIO 0 |

### SX1278 Connections (Both Units)

| SX1278 pin | ESP32 connection |
| --- | --- |
| VCC | Regulated 3.3 V |
| GND | GND |
| SCK | GPIO 18 |
| MISO | GPIO 19 |
| MOSI | GPIO 23 |
| NSS | GPIO 27 |
| RESET | GPIO 14 |
| DIO0–DIO5 | Not connected (register polling) |
| ANT | Suitable 433 MHz antenna |

### Bridge Unit

| Component | Pin | ESP32 connection |
| --- | --- | --- |
| SSD1306 | VCC | 3.3 V |
| SSD1306 | GND | GND |
| SSD1306 | SDA | GPIO 21 |
| SSD1306 | SCL | GPIO 22 |
| Buzzer driver | Control | GPIO 25 |
| External LED | Anode | GPIO 26 through 330 ohm resistor |
| External LED | Cathode | GND |

Use a common ground, a stable radio power supply and a suitable buzzer driver. Do not connect a 5 V buzzer directly to an ESP32 GPIO or apply 5 V to the SX1278. Connect the antennas before radio operation.

## Detection Methodology

A fall candidate is detected when the magnitude remains below the free-fall threshold for the configured duration or exceeds the impact threshold. The fall event is retained for a limited window to allow water-contact detection. Once water is detected, the confirmation timer begins. A sustained dry condition cancels a pending alert. A confirmed emergency is latched and retransmitted periodically.

The gyroscope is configured and read by the sensor driver, but the current threshold-based decision primarily uses acceleration data.

| Parameter | Initial firmware setting |
----------------------------------------
| Accelerometer range | +/-8 g |
| Gyroscope range | +/-500 degrees/s |
| Sensor sampling rate | 100 Hz |
| Free-fall threshold | Below 0.5 g for 80 ms |
| Impact threshold | At least 2.5 g |
| Fall event window | 5 seconds |
| Water confirmation | 10 seconds |
| ADC resolution | 12 bits |
| Wet / dry ADC thresholds | 1500 / 1000 (initial raw values) |
| Wet / dry debounce | 200 / 500 ms |
| Emergency retransmission | 5 seconds |

Thresholds are initial configuration values, not validated performance limits. Calibrate them using the actual hardware and representative water conditions.

## LoRa Configuration

Both radios must use matching parameters.

| Parameter | Setting |
-----------------------
| Frequency | 433 MHz |
| Bandwidth | 125 kHz |
| Spreading factor | SF7 |
| Coding rate | 4/5 |
| Header mode | Explicit |
| CRC | Enabled |
| Sync word | 0x12 |
| SPI clock | 1 MHz |

The system uses raw LoRa packets rather than LoRaWAN. The bridge checks the expected message format; this is not cryptographic authentication.

### Packet Format

```text
MOB|ID=01|MAN OVERBOARD
MOB|ID=01|CLEAR
```

The `CLEAR` message is provided for the manual communication test. It is not a verified rescue confirmation or an authorized operational emergency cancellation mechanism.

## Firmware and Development Environment

- ESP-IDF v5.5.5
- Embedded C and FreeRTOS
- ESP-IDF CMake build system
- Visual Studio Code with ESP-IDF extension (optional)
- Native I2C (`driver/i2c_master.h`), SPI, GPIO and ADC oneshot drivers
- `k0i05/esp_ssd1306` OLED component (version 1.1.8 targeted by the display example)

### Suggested Repository Structure

```text
man-overboard-system/
├── README.md
├── wearable/
│   ├── CMakeLists.txt
│   └── main/
│       ├── CMakeLists.txt
│       ├── main.c
│       ├── mpu6050.c
│       ├── mpu6050.h
│       ├── lora.c
│       └── lora.h
└── bridge/
    ├── CMakeLists.txt
    └── main/
        ├── CMakeLists.txt
        ├── main.c
        ├── lora.c
        ├── lora.h
        └── idf_component.yml
```

The layout above is a suggested organization; adjust directory names to match the actual repository. Keep the radio driver settings identical on both units. The BOOT-button test applications can be maintained separately from the automatic detection firmware.

## Build and Flash

Install and activate ESP-IDF v5.5.5. From the root of each ESP-IDF project, run:

```bash
idf.py set-target esp32
idf.py build
idf.py -p COM3 flash monitor
```

Replace `COM3` with the serial port of the connected board (for example, `/dev/ttyUSB0` on Linux). Flash the corresponding wearable and bridge firmware to their respective boards.

The custom MPU6050 driver uses the modern I2C API. Remove any unused legacy `espressif/mpu6050` dependency if it causes a driver compatibility error.

## Manual Communication Test

The button-based test bypasses sensor detection and the 10-second timer to isolate the wireless link and bridge outputs.

1. Flash the matching manual test firmware to both ESP32 boards.
2. Connect both antennas and power on both units.
3. Wait for the bridge to enter continuous receive mode.
4. Press and release the wearable BOOT button once. The transmitter sends the emergency packet.
5. Verify that the bridge LED illuminates and the buzzer toggles every 500 ms.
6. Press and release the wearable BOOT button again. The transmitter sends the clear packet.
7. Verify that the bridge LED and buzzer switch off.

The current status is retransmitted approximately every five seconds in this test. No bridge-side button press is required. Do not hold BOOT while resetting the ESP32, as this may enter firmware download mode.

## Testing and Validation

| Test scenario | Expected outcome |
| --- | --- |
| Normal movement without water | No emergency |
| Sudden movement without water | Fall candidate expires |
| Water contact without fall | No emergency |
| Fall followed by sustained water detection | Emergency after confirmation |
| Sustained dry condition during confirmation | Pending alert cancelled |
| Valid emergency packet received | LED on and buzzer beeping |
| Valid clear packet received in manual test | LED and buzzer off |
| Invalid packet | No change in alarm state |

These are expected outcomes, not measured test results. Record actual detection performance, communication range, alert latency and power consumption after controlled bench testing.

## Limitations

- Sensor thresholds require calibration; false alarms and missed detections remain possible.
- Water and body obstruction can significantly attenuate radio signals.
- The confirmation timer introduces an intentional alert delay.
- Packet retransmission does not guarantee delivery; acknowledgement and link-loss detection are not implemented in the current design.
- GPS tracking, authenticated messages and verified rescue confirmation are not implemented.
- The exposed water sensor is susceptible to corrosion, and the enclosure requires waterproofing validation.
- Radio operation must comply with applicable local frequency, power and airtime regulations.

## Future Improvements

- GPS-based location reporting.
- Bidirectional LoRa communication with delivery acknowledgement.
- Heartbeat packets and battery monitoring.
- Manual SOS activation and authorized bridge-side alarm clearance.
- Multiple wearable IDs and authenticated communication.
- Waterproof enclosure and corrosion-resistant sensing.
- Improved fall classification and controlled performance validation.

## Project Status and Safety Notice

This project is an educational engineering prototype. The architecture and firmware configurations describe the intended implementation; full hardware validation and measured performance are not established here. The standalone button test and automatic sensor-based detection are distinct firmware modes. OLED integration may be optional in the standalone receiver test.

This system is not a certified maritime lifesaving device and must not replace approved emergency equipment or procedures. Conduct tests on a bench using simulated falls and controlled water contact, without exposing powered electronics or a person to unsafe conditions.

## References

- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/)
- [Espressif ESP32 documentation](https://www.espressif.com/en/products/socs/esp32)
- [Semtech SX1278 product documentation](https://www.semtech.com/products/wireless-rf/lora-connect/sx1278)
- [SSD1306 ESP-IDF component](https://components.espressif.com/components/k0i05/esp_ssd1306)

## Project Team

Department of Electronics and Telecommunication Engineering  
Nutan College of Engineering and Research, Talegaon, Pune  
Academic Year: 2026–2027

Govind Bang
