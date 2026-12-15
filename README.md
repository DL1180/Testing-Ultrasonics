# Autonomous wheelchair — ESP32 firmware

One integrated ESP-IDF application for the directly wired XIAO ESP32-S3 Plus. The Raspberry Pi 5 handles ROS 2, mapping, localization and navigation. The ESP32 handles ultrasonic measurements, USB communication, safety decisions and Sabertooth motor commands. No custom PCB is required by this code.

**Status:** commissioning candidate, not validated for occupied use. Code is written, but compilation, hardware tests, calibration, Pi bridge integration and independent stopping/holding protection still need verification. Motor output is inhibited by default. Do not bypass the independent hardware stop or driver timeout.

## Contents
1. [Development environment](#1-development-environment)
2. [Get the code and connect the ESP32](#2-get-the-code-and-connect-the-esp32)
3. [Repository structure and modules](#3-repository-structure-and-modules)
4. [Build and upload](#4-build-and-upload)
5. [Hardware and wiring](#5-hardware-and-wiring)
6. [ESP32 test plan](#6-esp32-test-plan)
7. [Calibration](#7-calibration)
8. [Final firmware and integration tests](#8-final-firmware-and-integration-tests)
9. [ROS communication](#9-ros-communication)
10. [Troubleshooting](#10-troubleshooting)

## 1. Development environment

| Item | Environment / setting |
|---|---|
| Development computer | Ubuntu Linux or Ubuntu under WSL2 on Windows |
| Editor (optional) | VS Code with PlatformIO IDE extension |
| Firmware language | C |
| Framework | ESP-IDF / FreeRTOS (not Arduino) |
| Build tool | PlatformIO Core (pio) |
| Platform | espressif32 @ 9.0.0 (pinned in platformio.ini) |
| Board | XIAO ESP32-S3 Plus; standard seeed_xiao_esp32s3 board definition with 16 MB flash override |
| Pi connection | Native USB Serial/JTAG, normally /dev/ttyACM0 |
| Motor driver | Sabertooth 2x32, UART1, 9600 baud, 8N1 |
| Monitor setting | 115200 (USB virtual serial) |
| Host telemetry tool | Python 3, pyserial |

You do not need to install ESP-IDF separately for the PlatformIO workflow. PlatformIO obtains the framework and compiler on the first build. You do not need ROS installed to compile or run the standalone ESP32 hardware tests. Use Ubuntu terminal commands below unless labeled PowerShell.

### First-time installation

```bash
sudo apt update
sudo apt install git python3 python3-venv pipx
pipx ensurepath
```

Close and reopen the terminal (or reload your shell), then:

```bash
pipx install platformio
pio --version
git --version
python3 --version
```

If PlatformIO is already installed, simply check `pio --version`. If using VS Code, open the repository root through File > Open Folder or `code .` if the VS Code command is installed. PlatformIO GUI Build/Upload actions are alternatives to the terminal commands, not additional required steps.

## 2. Get the code and connect the ESP32

New checkout:

```bash
cd ~
git clone -b main https://github.com/DL1180/Testing-Ultrasonics.git
cd Testing-Ultrasonics
```

Existing checkout (preserve local changes before switching or pulling):

```bash
cd ~/Testing-Ultrasonics
git status
git fetch origin
git switch main
git pull --ff-only
```

### Windows + WSL2 only

Install usbipd-win on Windows if needed. In Windows Administrator PowerShell:

```powershell
usbipd list
usbipd bind --busid X-X
```

Replace X-X with the actual XIAO BUSID; bind only if not already shared. With WSL running, attach from PowerShell:

```powershell
usbipd attach --wsl --busid X-X
```

On native Ubuntu or Raspberry Pi Linux, skip USBIP. Connect the XIAO using a USB data cable. In Ubuntu:

```bash
ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null
pio device list
export PORT=/dev/ttyACM0
```

Use the actual port, not necessarily ttyACM0. Repeat the export in each new shell. If native Linux denies serial access, use `sudo usermod -aG dialout "$USER"`, then log out and back in. WSL may need reattachment after USB reset/disconnect.

## 3. Repository structure and modules

```text
Testing-Ultrasonics/
  README.md
  CMakeLists.txt
  platformio.ini
  sdkconfig.defaults
  main/
    main.c
    config.h
    CMakeLists.txt
  components/
    comms/
    io_ultrasonic/
    io_sabertooth/
    drive_control/
    safety/
  tests/
    uart_loopback/
    uart_raw/
    sabertooth/
    motor_motion/
    multi_sensor/
    run_unit_tests.py
    test_drive.c
    test_safety.c
    test_usb.py
  tools/
    read_status.py
  old_code/
    ultrasonic_1/
    ultrasonic_2/
```

| Module | Responsibility |
|---|---|
| main/main.c | Initialize hardware, poll USB/sensors, evaluate safety, calculate motor commands, send output and telemetry |
| main/config.h | Installed sensor count (1–4), commissioning declaration |
| comms | Receive binary Pi commands, transmit ASCII DIST and STATUS records |
| io_ultrasonic | Direct GPIO trigger, interrupt-timed echo, sequential ranging in meters, validity and age |
| io_sabertooth | UART motor commands and feedback parsing |
| drive_control | Convert requested linear/angular velocity to bounded left/right outputs; calibration in drive_config.h |
| safety | Obstacle, invalid measurement and communication timeout checks |

All five components compile into the **one root firmware**. Tests are small independent applications using the same hardware modules where applicable. Uploading a test replaces the application on the ESP32, not the source files. Upload the root application again after testing. old_code contains historical projects only; they are not compiled by the root build.

## 4. Build and upload

Commands from the root project:

```bash
cd ~/Testing-Ultrasonics
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

- `pio run` compiles; it does not require connected hardware.
- `pio run -t upload` builds if necessary and flashes the connected ESP32.
- `pio device monitor` displays serial output. Exit with Ctrl+C (or Ctrl+] if using a monitor that supports it).
- Close the monitor, Python reader and ROS serial node before uploading or opening another reader.
- First build downloads the toolchain. Build success does not imply upload or hardware success.
- Check the reported flash size against the Plus board. The root console is disabled intentionally; application telemetry is sent directly over USB.
- Each test has its own platformio.ini. Run the same commands from that test directory, or use `pio run -d tests/<name>` from the root.

## 5. Hardware and wiring

Before uploading or powered testing, verify the battery/buck outputs, common ground, individual ECHO level shifting, Sabertooth S2 voltage, fusing, motor and battery ratings, independent hardware stop, driver timeout, and safe braking/holding arrangement. Disconnect motor power for electrical and communications tests. Use qualified supervision for powered testing, no occupant, secure lifted drive wheels, and an independent stop. Zero command is not a mechanical holding brake.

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

## 6. ESP32 test plan

### Run in this order

| Order | Test | Why / prerequisite |
|---|---|---|
| 1 | Host drive and safety unit tests | No hardware needed. Catch logic errors first. |
| 2 | Electrical checks | Verify power, wiring and independent protection. |
| 3 | Raw UART (A) | Verify Sabertooth replies. If it fails, run loopback (B). |
| 4 | Feedback (C) | Verify parsed values. Requires working UART. |
| 5 | Ultrasonic (D) | Verify all installed sensors. Can run in parallel with A–C. |
| 6 | Root firmware + stationary USB test | Verify command reception and timeout. Motors disconnected. |
| 7 | Motor motion (E) | Identify channels and polarity. Requires verified hardware protection and feedback. |
| 8 | Calibration | Measure actual geometry, speed and stopping behavior. |
| 9 | Root firmware integration | Re-upload root code; verify fault behavior and guarded movement. |
| 10 | ROS integration | Verify the Pi bridge and navigation. |

Stop at failed prerequisites. Do not use a failed test as a reason to disable protection. Host tests and stationary diagnostics do not certify the wheelchair for occupied use. See section 8 for software test commands.

### What is ready?

| Test | Location | When to run |
|---|---|---|
| UART loopback | tests/uart_loopback | Optional fault isolation if driver communication fails |
| Raw Sabertooth reply | tests/uart_raw | Required until the previous no-response issue is resolved |
| Driver feedback | tests/sabertooth | Required before motor tests |
| Ultrasonic sensors | tests/multi_sensor | Required for each installed sensor |
| Motor movement/polarity | tests/motor_motion | Required for calibration, after hardware safety verification |
| USB/ROS, integrated motor and safety tests | Root application | Required after individual tests |
| Host drive and safety unit tests | tests/run_unit_tests.py | Run first; no hardware |
| Stationary USB test | tests/test_usb.py | Run on root firmware before powered integration |

Five standalone test programs are written, not yet verified by compiling or running them. Do not mark a test passed merely because its code exists.

### Test A — Raw Sabertooth communication

**Purpose:** Determine whether the ESP32 can receive a response from the motor driver. Previously, zero received bytes were reported. This must be resolved before relying on driver feedback.

**Setup:** Motors disconnected, driver powered in its verified stationary configuration, common ground and safe signal voltage translation. TX GPIO43 to S1, RX GPIO44 from S2.

```bash
cd ~/Testing-Ultrasonics/tests/uart_raw
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

The test sends the battery query `M1: getb\r\n` and prints TX byte count, RX byte count and raw response/hex. Example: `TX=10 RX=0` indicates nothing received within the read window, not a battery voltage of zero. Record actual raw response; verify it against the manufacturer's protocol. If RX remains zero, check power, serial settings, S1/S2 wiring and signal levels. Run Test B to isolate the ESP32 UART.

### Test B — UART loopback (only if needed)

**Purpose:** Separate an ESP32 UART fault from a Sabertooth or wiring fault.

**Setup:** Disconnect Sabertooth and motor supply; ESP32 USB-powered only. Temporarily jumper D6 (GPIO43 TX) to D7 (GPIO44 RX). Remove jumper after test and before reconnecting the driver.

```bash
cd ~/Testing-Ultrasonics/tests/uart_loopback
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

Expected: TX and RX counts match, the received bytes match LOOPBACK, and PASS is printed. A passing loopback does not establish that the driver responds.

### Test C — Sabertooth parsed feedback

**Purpose:** Verify the parser used by the final firmware, not merely raw UART bytes. The current autonomous application requires all five feedback readings to be valid for movement permission.

**Setup:** Restore verified stationary driver wiring; motors disconnected.

```bash
cd ~/Testing-Ultrasonics/tests/sabertooth
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

Expected output format (example only):

```text
Battery V=24.5 M1 A=0.0 M2 A=0.0 M1 C=25.0 M2 C=25.0
```

Compare actual voltage, current and temperature to DEScribe or suitable reference instruments. NA means unavailable, not zero. Record voltage, both currents, both temperatures and any missing readings. If raw replies work but parsed readings are NA, save raw text/hex for parser diagnosis. Verify independent hardware stop and driver timeout using suitable test equipment before progressing; this printout alone does not prove stopping works.

### Test D — All ultrasonic sensors

**Purpose:** Verify each sensor's wiring, distance accuracy, order, crosstalk, update timing and invalid-reading handling before integrating motor output.

Set `INSTALLED_SENSORS` in `main/config.h` to the physically installed count (1–4). The test and root firmware share this setting.

```bash
cd ~/Testing-Ultrasonics/tests/multi_sensor
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

Expected for two sensors: `DIST,0.350,0.620`. For four sensors: `DIST,0.350,0.620,1.250,0.850`. All distances are meters; invalid/no echo is -1.000. Move a flat target to known distances, one sensor at a time; compare with a ruler and check other columns for interference. With motor power disconnected, safely power down before changing sensor wiring and then test missing-sensor handling. Record error, ordering, coverage and update latency. Four sensors trigger sequentially at least 65 ms apart (about 3.85 fresh readings/s per sensor maximum); test print rate is about 6.7 Hz and may repeat readings. Invalid readings must not be treated as clear space.

### Test E — Independent motor movement and polarity

**Purpose:** Identify physical motor channels and forward direction before involving ROS or obstacle logic. The test is not an autonomous driving program and does not establish steady-state speed calibration.

**Prerequisites:** Qualified supervision, securely lifted drive wheels, no occupant, verified electrical configuration, independent hardware stop and validated driver timeout. Driver feedback must be valid. Do not bypass interlocks. The test starts inhibited with `BENCH_MOTION_VERIFIED=0` in its main.c; this is a commissioning declaration, not a workaround for failed tests.

```bash
cd ~/Testing-Ultrasonics/tests/motor_motion
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

The test prints its command menu and accepts explicit single-character requests. It does not automatically cycle or run on boot. Commands: a arms one request for up to one second; 1/2 request M1 positive/negative, 3/4 request M2 positive/negative, x requests stop. The pulse is nominally 300 ms at limited output. A hardware timeout remains necessary in case firmware hangs. The serial stop is not a replacement for independent protection. The motion path is available only after bench commissioning; default build does not move.

Record which physical wheel corresponds to M1/M2 and which polarity corresponds to forward rotation. A short unloaded pulse is insufficient to determine a steady wheel speed, loaded performance or stopping distance.

## 7. Calibration

The final structure stays the same. Enter measured values in the corresponding headers after controlled tests. No assumption of calibrated speed from nominal RPM.

| Measurement / decision | Configuration | Why |
|---|---|---|
| Powered wheel center-to-center track | drive_config.h: WHEEL_SPACING_MM | Differential turning geometry |
| Physical channel assignment | MOTOR1_IS_LEFT | Prevent swapping wheels |
| Physical forward direction | MOTOR1_FORWARD_SIGN, MOTOR2_FORWARD_SIGN | Prevent reverse or incorrect turns |
| Measured left/right speed at chosen output limit | LEFT_SPEED_AT_LIMIT_MMPS, RIGHT_SPEED_AT_LIMIT_MMPS | Convert velocity to open-loop motor commands |
| Validated operating limits | MOTOR_OUTPUT_LIMIT, MAX_LINEAR_MMPS, MAX_ANGULAR_MRADPS | Bound requested movement |
| Actual sensor count and coverage | main/config.h: INSTALLED_SENSORS | Correct GPIOs, telemetry and safety inputs |
| Validated stopping/clearance thresholds | safety.h: STOP_DISTANCE_M, CLEAR_DISTANCE_M | Account for latency and stopping distance |

Wheel speed is open loop without encoders. Separate supervised speed and stopping-distance measurements are needed under representative conditions; no dedicated calibration automation currently exists. Initial thresholds and wheel geometry estimates are provisional. The commissioning flags ENABLE_MOTOR_OUTPUT and HARDWARE_COMMISSIONED remain zero until qualified validation; they do not solve missing feedback or inadequate hardware protection.

## 8. Final firmware and integration tests

After standalone tests, return to the root and upload the single integrated firmware:

```bash
cd ~/Testing-Ultrasonics
pio run
pio run -t upload --upload-port "$PORT"
```

For read-only telemetry, either open the monitor or use the Python tool (not both):

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install pyserial
python tools/read_status.py "$PORT"
```

Exit with Ctrl+C. The reader never sends motor commands. Close it before the ROS bridge starts.

### Integration verification matrix

Start with motor power disconnected. Run the USB test first. Then use the verified Pi bridge. Only progress to guarded powered testing after hardware commissioning.

| Test | Expected / pass condition |
|---|---|
| Startup | Zero output; safety inhibited until conditions met |
| DIST reception | Correct count, meters, invalid sentinel |
| STATUS reception | Correct fields, valid feedback mask |
| Valid/invalid command | Accept compatible packet, reject malformed/unsupported data |
| Forward, reverse, left/right, zero | Correct calculated outputs, then correct guarded wheel behavior |
| Obstacle and invalid sensor | Stop/inhibit; no unsolicited restart |
| Stale measurement | Inhibit if freshness limit exceeded |
| USB unplug / Pi stops sending | Command timeout (250 ms nominal), output zero; verify actual latency |
| Driver feedback lost | Inhibit; verify driver hardware timeout independently |
| Navigation cancel | Disable command and stop |
| Restart and rearm | No automatic movement; fresh explicit rearm required |
| Independent stop and power failure | Independently verified physical stop and holding behavior |

Record actual results and failures. Verify stopping distance, independent emergency stopping and holding on the physical system; software checks alone are insufficient. Navigation/SLAM/arrival tests are on the Pi and are outside the ESP32 standalone test suite.

### Software test commands

**Host unit tests (run first):**
```bash
cd ~/Testing-Ultrasonics
sudo apt install build-essential
python3 tests/run_unit_tests.py
```
Compiles production drive_control.c and safety.c on Linux/WSL. Uses temporary synthetic calibration values for drive math, never changes firmware settings. Tests disabled output, invalid calibration, forward/reverse, turns, saturation, swapped motor channels and polarity. Safety tests cover obstacle hysteresis, invalid values, count, timeout and invalid mode. They do not test physical stopping, sensor freshness acquisition, driver feedback failure or the main-loop rearm state machine.

**USB test (after uploading root firmware):**
Disconnect motor power. Keep commissioning flags disabled. Close every other serial reader. Activate the Python environment from section 8.
```bash
python tests/test_usb.py "$PORT" --motors-disconnected
```
Sends only zero-velocity, disabled commands. Checks STATUS flags for valid commands, bad checksums, invalid version, communication loss and neutral reset. It cannot prove successful rearm or physical stopping. Verify those separately during guarded integration. The utility does not require ROS.

## 9. ROS communication

The Pi is the ROS 2 host (not the ESP32). The bridge owns the USB port, subscribes to velocity requests, converts SI velocities to the existing command packet units, and routes DIST/STATUS to ROS consumers. Do not run competing readers. The existing ultrasonic node can preserve its DIST parser if it already filters the prefix; set its sensor count to match the ESP32. Wheel encoder odometry is not provided; the Pi bridge and navigation stack are not verified in this repository.

## Pi protocol
Existing AA TYPE LENGTH PAYLOAD XOR format unchanged. Send type 01 version 1 mode 2, signed mm/s and mrad/s. Flags bit0 enable, bit1 reset. For explicit rearm after healthy state: send disabled zero reset (flags 2), then enabled zero (flags 1), then fresh commands at 10 Hz or faster; timeout 250 ms. Do not batch reset and enable into one poll. Send disabled zero on navigation cancellation. The Pi must not continually resend stale velocity. Device-to-Pi output is now ASCII DIST and STATUS lines (see below). The old binary status type 04 is not emitted by the root application. A full ROS bridge and localization stack are outside this ESP32 repository and must be validated against this protocol.

## Ultrasonic output — same format as ultrasonic_2
Edit only `main/config.h`: `#define INSTALLED_SENSORS 4` (1–4). The root application and multi_sensor test use this same value. Rebuild and upload after changing it. Sensors occupy the first N entries of the wiring table, in order.
Examples:
- 2: `DIST,0.350,0.620`
- 3: `DIST,0.350,0.620,1.250`
- 4: `DIST,0.350,0.620,1.250,0.850`

All distances are meters with three decimals. Invalid/no echo is -1.000. There are exactly N values. The root firmware publishes nominally every 100 ms; the multi_sensor test every 150 ms. Individual readings refresh sequentially and may repeat.

Root USB output also includes a separate ASCII line:
`STATUS,mode,safety_flags,fault_flags,drive_mv,feedback_mask,battery_0.1V,m1_0.1A,m2_0.1A,m1_C,m2_C`
Flags and mask are decimal integers; invalid feedback is identified by its mask bit, not its numeric value. A reader interested only in distances must ignore lines not starting with DIST,. No binary bytes are intentionally emitted on device-to-Pi application telemetry. Binary Pi-to-ESP motor commands remain unchanged. The original sensor-only test emits DIST lines only.

ROS publisher compatibility: if it already filters DIST lines, the only sensor parser change is the configured count. If it assumes every line is DIST or another process opens the same serial device, adjust the reader/bridge accordingly. Verify against the actual ROS node; it is not included here. Keep invalid readings distinct from valid ranges.

## 10. Troubleshooting

| Symptom | Check |
|---|---|
| pio: command not found | Reopen shell after pipx ensurepath; check pio --version |
| Port missing | Data cable, pio device list, WSL usbipd list/attach |
| Permission denied | dialout group and new login |
| Port busy | Close monitor, Python reader, ROS bridge; sudo fuser -v "$PORT" |
| Stale build configuration | Back up local changes; try pio run -t clean, then rebuild; verify generated sdkconfig and flash settings |
| No Sabertooth response | Test A, then B; verify wiring, voltages, driver settings |
| Raw response but NA feedback | Save raw bytes; check response format against parser |
| DIST invalid | Check count, sensor power, ECHO divider, target range and sensor interference |
| Motors do not move | Default inhibition is intentional; inspect feedback, calibration and safety status; do not bypass protection |

References: [Sabertooth 2x32 manual](https://www.dimensionengineering.com/datasheets/Sabertooth2x32.pdf), [Seeed XIAO ESP32S3 documentation](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/).
