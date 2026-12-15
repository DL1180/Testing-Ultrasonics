# Autonomous Wheelchair — Direct-Wired ESP32 Firmware

This repository contains the direct-wired XIAO ESP32-S3 Plus firmware and commissioning tests. The original ultrasonic_1 and ultrasonic_2 projects remain unchanged. The separate ESP32 PCB repository is not used here.

## Hardware
- Raspberry Pi 5: ROS 2 navigation, LiDAR, RealSense and user interface.
- XIAO ESP32-S3 Plus: ultrasonic measurements, USB commands/status and Sabertooth UART.
- Sabertooth 2x32: two brushed motor channels, M1 left and M2 right (verify).
- Fused 24 V battery system, master disconnect and regulated 5 V logic supply.
- Two installed HC-SR04 sensors by default; up to four supported.
- No custom PCBs, I2C expander, shift registers, mux, joystick, deadman, mode switch, separate logic battery measurement or mechanical brake output.

**Commissioning only:** motor output is always zero in this revision. No passenger testing. An independent hardware stop, verified driver timeout, motor calibration and stopping performance are required before motion is commissioned. Zero command is not a mechanical holding brake. Secure wheels off the ground and disconnect motors for electrical tests. Do not rely on firmware to protect people.

## Wiring
| Device | Signal | XIAO | GPIO |
|---|---|---|---|
| US1 | TRIG / ECHO | D0 / D1 | 1 / 2 |
| US2 | TRIG / ECHO | D10 / D9 | 9 / 8 |
| US3 | TRIG / ECHO | D3 / D4 | 4 / 5 |
| US4 | TRIG / ECHO | D5 / D8 | 6 / 7 |
| Sabertooth | S1 RX | D6 TX | 43 |
| Sabertooth | S2 TX | D7 RX | 44 |
| Sabertooth | 0V | GND | — |
| Pi | USB data | USB-C | native USB |
| Spare | strapping pin, leave unused | D2 | 3 |

Power each HC-SR04 from regulated 5 V, common ground. For each ECHO: 10k resistor from sensor ECHO to ESP input, 15k from input to GND (nominal 3.0 V at 5 V). Verify TRIG accepts 3.3 V. Verify S2 voltage and use suitable level translation before connecting to ESP32 RX; do not assume 5 V tolerance. Do not connect Sabertooth 5V to USB-powered XIAO. Avoid backfeeding USB or buck supplies; choose a verified single logic power arrangement. Use secure insulated connections, not loose breadboards for vehicle operation.

## Sabertooth configuration
Reference: https://www.dimensionengineering.com/datasheets/Sabertooth2x32.pdf
| DIP | Position | Meaning |
|---|---|---|
| 1 | OFF | serial mode |
| 2 | OFF | serial mode |
| 3 | OFF | battery protection |
| 4 | ON | packet/plain text |
| 5 | ON | address 128 |
| 6 | OFF | hardware E-stop enabled |

A1/A2 are active-low stop inputs with internal pulldowns in this mode. Leave the hardware protection active for stationary testing. Do not bypass it to make the motors move. Have an independent stop circuit designed and validated before motion. In DEScribe download settings, verify Serial and USB: 9600 baud, 8N1, addresses 1 and 2, 0.25 s serial timeout, no inversion or line sharing. Upload only verified changes and read them back. Verify battery chemistry, BMS series and regenerative current rating, voltage limits, current limits, fusing and motor ratings. Do not use the observed 64 A peak setting as an assumed safe motor current. P1/P2 not used for mechanical brakes. USB diagnostics can work even when S1/S2 do not; battery supply is required for the normal powered bench test. Disconnect motors before testing.

## Repository structure
- backup_firmware/main: application, installed sensor count in system_config.h.
- components/io_ultrasonic: direct GPIO, edge interrupt timestamps, sequential triggers, distance in meters.
- components/io_sabertooth: UART1 at 9600, zero/legacy packet motor commands, feedback polling.
- components/drive_control: differential drive conversion and calibration settings; disabled and not invoked for movement in commissioning application.
- components/safety: obstacle hysteresis, invalid reading and Pi timeout checks; only installed sensors evaluated.
- components/comms: native USB Serial/JTAG binary protocol.
- backup_firmware/tools/read_status.py: read-only telemetry.
- tests: independent applications using shared modules where appropriate.
- ultrasonic_1, ultrasonic_2: original historical projects, preserved.

## Timing and data
10 us trigger, at least 65 ms between triggers, 30 ms echo timeout, valid range 0.02–4 m, stale after 1 s. Distance = echo duration in microseconds × 0.0001715 m. Approximate per-sensor maximum: 7.7 Hz for two, 5.1 Hz for three, 3.85 Hz for four; scheduling overhead reduces this. Telemetry 10 Hz can repeat measurements. Invalid/no echo is not clear space. Provisional stop 2.0 m and clear 2.2 m require validation; open space may yield no echo and inhibit movement. No rear/side coverage unless sensors are installed and positioned there. Motor zero heartbeat nominal 20 ms, Pi command timeout 250 ms. Feedback polls battery voltage, two currents and two controller temperatures; validity mask and 2 s age limit. No inferred battery percentage or wheel speed.

## First-time installation (Ubuntu / WSL)
1. Install Git, Python and pipx:
   ```bash
   sudo apt update
   sudo apt install git python3 python3-venv pipx
   pipx ensurepath
   ```
2. Open a new terminal, then:
   ```bash
   pipx install platformio
   pio --version
   git clone https://github.com/DL1180/Testing-Ultrasonics.git
   cd Testing-Ultrasonics
   ```
   Existing checkout: use git status first, preserve local changes, then git pull --ff-only. Do not overwrite uncommitted test edits.
3. Plug in XIAO using a data-capable USB cable. On WSL install usbipd-win on Windows if needed. In Administrator PowerShell run usbipd list, then usbipd bind --busid X-X (if not shared), then usbipd attach --wsl --busid X-X. Replace X-X with actual device BUSID. In Ubuntu run ls /dev/ttyACM* and use actual port. Native Linux may require dialout membership and a fresh login.
4. Select a project directory (see tests below). Each contains platformio.ini. Build with pio run; first build downloads toolchain. Platform espressif32 9.0.0, ESP-IDF, standard XIAO board definition with 16 MB flash override for Plus. If generated sdkconfig from an older build conflicts, back it up and regenerate it and .pio; verify boot flash size.
5. Close any monitor before uploading:
   ```bash
   pio run -t upload --upload-port /dev/ttyACM0
   pio device monitor --port /dev/ttyACM0
   ```
   Substitute actual port. Ctrl+C or Ctrl+] exits monitor. If port disappears, check usbipd attachment and ls again. If permission denied, check dialout. If busy, sudo fuser -v /dev/ttyACM0. Build success is not upload success.

## Commissioning tests — run in order
Each test is a separate PlatformIO project; uploading replaces the previous application. Motors disconnected for all tests. Run the build/upload/monitor commands above from the specified directory.

| Project | Purpose | Procedure and pass condition |
|---|---|---|
| tests/uart_loopback | Isolate ESP UART hardware | Disconnect Sabertooth signals with power off; jumper D6 to D7; USB power only. Expect PASS and matching bytes. Remove jumper afterwards. |
| tests/uart_raw | Isolate Sabertooth reply | With motors disconnected, driver powered and protected, verified voltage translation/common ground, connect S1/S2. Sends only battery query, prints raw bytes. RX=0 means no bytes in 200 ms; verify scope, settings, wiring and command compatibility. |
| tests/sabertooth | Verify parsed feedback | Same stationary wiring; sends zero commands and polls five readings. Compare with DEScribe. NA is missing/invalid, not zero. |
| tests/single_sensor | Verify one sensor and divider | Wire US1 only; move flat target at known distances; DIST in meters, -1 invalid. |
| tests/dual_sensor | Verify sequential operation | Wire US1/US2; vary targets separately; verify each column and unplug detection. |
| tests/multi_sensor | Verify 3/4 sensor wiring | Set SENSOR_COUNT in main/main.c to actual 3 or 4; test all columns, crosstalk and missing echoes. |
| backup_firmware | Integrated stationary telemetry | Configure INSTALLED_SENSORS, upload, use Python reader below. Confirm invalid sensors, missing feedback and Pi timeout are indicated. No nonzero motor output. |

If UART raw succeeds but parsed feedback fails, capture exact text/hex and compare with the manufacturer format before changing parser. The currently observed no-response fault is unresolved.

## Build integrated firmware
From repository root:
```bash
cd backup_firmware
pio run
pio run -t upload --upload-port /dev/ttyACM0
python3 -m venv .venv
source .venv/bin/activate
pip install pyserial
python tools/read_status.py /dev/ttyACM0
```
Do not run the text monitor simultaneously. Integrated console disabled because binary USB data shares the port. Reader sends no commands. Without Pi commands, timeout is expected.

## Pi protocol
Frame AA TYPE LENGTH PAYLOAD XOR (XOR of all preceding bytes). Little endian. Command type 01, 7 bytes: version 1, mode 2 autonomous, flags (bit0 enable, bit1 reset), signed int16 linear mm/s and angular mrad/s. Status type 04, 55 bytes, 8 distance and age slots; unused/invalid = 65535, SOC unknown = 255. Battery voltage from valid Sabertooth feedback; zero legacy fields are unavailable, not measured. Feedback mask bits 0–4: voltage in tenths V, M1/M2 current in tenths A, M1/M2 controller temperature C. Safety bits 0 obstacle, 1 invalid, 3 timeout, 4 mode, 5 latched, 6 inhibited; bit2 reserved. Fault bits 0 motor UART init/write, 2 ultrasonic init/runtime, 3 missing feedback. No motion command is acted on in this revision. Pi must support this protocol, not CSV. Read-only status is not a complete ROS integration.

## Remaining commissioning gates
Resolve UART feedback, validate actual sensor count/positions, verify driver timeout and independent stop, calibrate wheel track/speed/signs, confirm braking and power-loss behavior, validate ROS command/telemetry integration. The drive module is retained for later controlled motion integration, not enabled by changing a single flag. No occupied operation until qualified system safety review and validation. No hardware or PlatformIO build validation has been performed on this revision.

## Autonomous integration candidate
See [autonomous_firmware/README.md](autonomous_firmware/README.md) for the fixed autonomous application, measured calibration requirements, and the separate motor pulse test. The original backup_firmware remains stationary.
