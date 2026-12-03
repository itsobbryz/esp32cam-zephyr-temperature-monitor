# ESP32-CAM Temperature Monitoring System — Zephyr RTOS

![Language](https://img.shields.io/badge/Language-C-blue)
![RTOS](https://img.shields.io/badge/RTOS-Zephyr%204.3.0-6556a3)
![Platform](https://img.shields.io/badge/Platform-ESP32--CAM-orange)
![Sensor](https://img.shields.io/badge/Sensor-BME280-green)

An embedded temperature monitoring and alert system built using the ESP32-CAM, BME280 sensor, 16x2 I2C LCD, and red and green LED indicators. Developed in C using Zephyr RTOS 4.3.0, this project demonstrates native sensor, GPIO, and I2C APIs, Devicetree hardware configuration, and Kconfig-based driver selection.

This is the Zephyr RTOS counterpart of the ESP-IDF temperature monitoring project, using the same hardware arrangement with independently configured temperature thresholds.

## Features

- Continuous ambient temperature monitoring in degrees Celsius using Zephyr's BME280 sensor driver
- 16x2 HD44780 LCD with a PCF8574 I2C backpack
- Green LED for normal temperature and red LED for high temperature
- Temperature hysteresis with integer millidegree Celsius thresholds
- Automatic probing of LCD addresses `0x27` and `0x3F`
- Custom LCD driver using Zephyr I2C APIs
- Serial logging and sensor error handling
- Continued monitoring when the LCD is unavailable
- Standalone operation without Wi-Fi or internet access

## Hardware Requirements

- ESP32-CAM development board
- BME280 sensor module
- 16x2 HD44780 LCD with PCF8574 I2C backpack
- Red and green LEDs with 330-ohm current-limiting resistors
- Jumper wires, suitable power supply, and common ground
- USB-to-UART programmer or ESP32-CAM programming board
- Bidirectional I2C level shifter for a 5 V LCD backpack with 5 V signal pull-ups

## Pin Configuration

| Component | Signal | ESP32-CAM GPIO |
| --- | --- | --- |
| BME280 and LCD | SDA | GPIO 13 |
| BME280 and LCD | SCL | GPIO 14 |
| Green LED | Active-high output | GPIO 2 |
| Red LED | Active-high output | GPIO 15 |

The BME280 uses I2C address `0x76`. Both peripherals share the `i2c0` bus at standard speed (100 kHz). The LCD driver probes `0x27` and `0x3F`.

**Hardware notes:** Use 3.3 V for the BME280 as specified in the original wiring instructions. Keep ESP32 I2C signals at safe 3.3 V levels; a 5 V LCD backpack may require a bidirectional level shifter. GPIO 2 and GPIO 15 are boot-strapping pins. Disconnect conflicting microSD or other hardware from the selected GPIOs. The overlay disables `spi2` and `sdhc0` to avoid pin conflicts.

## Temperature Alert Logic

| Temperature | System behavior |
| --- | --- |
| At or above 27.0 °C | HIGH — red LED on |
| At or below 26.5 °C | NORMAL — green LED on |
| Between 26.5 °C and 27.0 °C | Retains previous status |

The 0.5 °C hysteresis band reduces repeated switching around the threshold. The system starts with its internal alert state set to normal and sleeps for one second between readings, in addition to processing and display time.

Thresholds can be configured in `src/main.c` in millidegrees Celsius:

```c
#define HIGH_MILLI_C    27000
#define NORMAL_MILLI_C  26500
```

If the sensor read fails, both LEDs turn off, a serial error is printed, and the LCD (if available) shows `SENSOR ERROR`. The program retries after one second. If LCD initialization or a display update fails, monitoring continues without the display.

## Software and Tools

- C programming language
- Zephyr RTOS v4.3.0 (original project version)
- Zephyr SDK and west
- CMake and Ninja
- Espressif HAL modules and required binary blobs
- Zephyr Sensor, GPIO, I2C and kernel APIs
- Devicetree and Kconfig

## Build and Flash

Install the [Zephyr development environment](https://docs.zephyrproject.org/4.3.0/develop/getting_started/index.html), using Zephyr v4.3.0 and its matching dependencies. Ensure the required Espressif HAL blobs are installed in your workspace.

**Compatibility note:** The original project documents an ESP32 revision 1.1 chip and enables `CONFIG_ESP32_USE_UNSUPPORTED_REVISION=y` in `prj.conf`. This is an experimental compatibility workaround, not a guarantee of hardware support. Review this setting for your own board.

Clone this repository into your existing Zephyr workspace using GitHub's **Code → HTTPS** clone URL. From the workspace root in PowerShell, activate your existing environment and build the application:

```powershell
.\.venv\Scripts\Activate.ps1
west build -p always -b esp32_cam/esp32/procpu .\esp32cam-zephyr-temperature-monitor
west flash --esp-device COM4
west espressif monitor
```

Replace `COM4` with your programmer's serial port and adjust the application directory if you cloned under a different name. Put the board into download mode if required. Close any existing serial monitor before flashing (the original setup uses `Ctrl+]` to exit). If needed, use a serial terminal at 115200 baud or check `west espressif monitor --help` for your installed version's port options.

## Project Structure

```text
esp32cam-zephyr-temperature-monitor/
├── src/
│   └── main.c          # Monitoring logic and custom LCD driver
├── app.overlay         # Devicetree hardware and pin configuration
├── CMakeLists.txt      # Application build configuration
├── prj.conf            # Kconfig settings and enabled drivers
├── .gitignore          # Excluded generated and local files
└── README.md           # Project documentation
```

The Zephyr workspace, SDK, virtual environment, downloaded dependencies and generated build output are not included in this repository.

## Example Display

Normal temperature:

```text
Temp: 25.20 C
STATUS: NORMAL
```

High temperature:

```text
Temp: 28.10 C
STATUS: HIGH
```

Example serial output:

```text
Temperature: 25.20 C | NORMAL | GREEN ON
Temperature: 28.10 C | HIGH | RED ON
```

These are illustrative outputs based on the source code, not captured hardware test results.

## Troubleshooting

- If `west` is unavailable, activate the workspace's Python virtual environment.
- If CMake or Ninja is missing, verify that the Zephyr toolchain and build tools are installed and available on PATH.
- If BME280 initialization fails, check the wiring, power, I2C address `0x76`, and Devicetree configuration.
- If the LCD is not detected, verify the PCF8574 backpack address, wiring, and signal voltage levels.
- If flashing fails because the serial port is busy, close the serial monitor and retry.

## Future Improvements

- Humidity and atmospheric pressure monitoring
- Wi-Fi-based remote monitoring
- Temperature data logging
- Configurable alert thresholds
- Automated firmware build checks
- Camera integration

## Project Scope

This application demonstrates embedded C, RTOS timing, native Zephyr device drivers, Devicetree, Kconfig, GPIO control, and I2C peripheral integration. Camera functionality, Wi-Fi monitoring, humidity and pressure display are not implemented in the current firmware.

The documentation reflects source inspection and the original project's build instructions. The firmware has not been independently compiled or tested on physical hardware as part of this documentation update.
