# Autonomous firmware — commissioning candidate

This is the sole integrated application. Historical projects are preserved on the original main branch. Pi uses native USB, not GPIO UART. The Pi performs localization, planning and navigation; this application executes velocity requests. Four sensors are configured by default; set INSTALLED_SENSORS (main/config.h) to the installed number only after verifying coverage. Wiring and setup are documented below.

## Build
From repository root:
```bash
pio run
pio run -t upload --upload-port /dev/ttyACM0
python3 -m venv .venv
source .venv/bin/activate
pip install pyserial
python tools/read_status.py /dev/ttyACM0
```
Close the reader before starting the Pi bridge. Build and upload have not been verified on hardware.

## Fixed control flow
USB command -> safety checks -> differential drive -> Sabertooth UART. Zero output at startup, missing/invalid ultrasonic data, obstacle, timeout, missing feedback, invalid mode, disabled command or latched fault. The main application sends actual calculated commands only after all commissioning gates and explicit rearm. A reset command is not a movement command. No automatic restart following fault. Motor output is open loop, not measured velocity.

## Tests (in order)
1. tests/uart_loopback: disconnect driver, verify TX/RX with jumper; isolates ESP hardware.
2. tests/uart_raw: motors disconnected; capture driver response. No RX means the feedback gate cannot pass; resolve electrical/protocol issue before movement.
3. tests/sabertooth: motors disconnected, compare voltage/current/temperature with DEScribe. Verify driver timeout and independent hardware stop using suitable test equipment. Verify S2 voltage translation. Zero output is not a brake.
4. tests/multi_sensor: verify all installed channels at measured distances, invalid/no echo, crosstalk, and coverage. Four sensors use eight GPIOs; per-channel update ~3.85 Hz maximum. Thresholds in safety.h are provisional; determine from measured stopping distance including sensing latency.
5. tests/motor_motion: independent, manually requested, time-limited single-channel pulses. Starts inhibited. With no occupant, securely elevated wheels, independent stop, validated driver timeout, qualified supervision and verified power system, commission the bench test. USB command a arms a single pulse, 1/2 selects M1 positive/negative, 3/4 M2 positive/negative, x stops. Each pulse lasts at most 300 ms nominal; hardware timeout required if firmware hangs. No automatic cycle. Record physical motor channel, forward signs and measured wheel speeds. Do not infer loaded speed from unloaded measurements. A separate supervised unloaded calibration at the chosen command limit is required; this brief pulse test does not establish steady speed.
6. Root firmware: first test with motor power disconnected; verify command protocol and stop status. After qualified commissioning only, repeat with wheels lifted and independently guarded. Test loss of Pi, obstacle, reset, invalid data, driver disconnect, E-stop and power loss. No occupied testing until system safety review.

## Values to measure (not guesses)
- WHEEL_SPACING_MM: center-to-center powered wheel track.
- MOTOR1_IS_LEFT, MOTOR1_FORWARD_SIGN, MOTOR2_FORWARD_SIGN: actual channel and polarity.
- LEFT_SPEED_AT_LIMIT_MMPS and RIGHT_SPEED_AT_LIMIT_MMPS: measured speed at configured MOTOR_OUTPUT_LIMIT.
- MAX_LINEAR_MMPS, MAX_ANGULAR_MRADPS and stopping thresholds: validated operating envelope.
- INSTALLED_SENSORS: actual count, placement and coverage.
- ENABLE_MOTOR_OUTPUT and HARDWARE_COMMISSIONED default to zero. They are commissioning declarations, not fixes for failed tests. No change to module structure is needed to record calibration.
- Battery BMS series/regen capability, fuse and disconnect ratings, brake/holding and independent stop must be verified by qualified personnel. No mechanical brake output is implemented.

## Pi protocol
Existing AA TYPE LENGTH PAYLOAD XOR format unchanged. Send type 01 version 1 mode 2, signed mm/s and mrad/s. Flags bit0 enable, bit1 reset. For explicit rearm after healthy state: send disabled zero reset (flags 2), then enabled zero (flags 1), then fresh commands at 10 Hz or faster; timeout 250 ms. Do not batch reset and enable into one poll. Send disabled zero on navigation cancellation. The Pi must not continually resend stale velocity. Device-to-Pi output is now ASCII DIST and STATUS lines (see below). The old binary status type 04 is not emitted by the root application. A full ROS bridge and localization stack are outside this ESP32 repository and must be validated against this protocol.

## References
https://www.dimensionengineering.com/datasheets/Sabertooth2x32.pdf
https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/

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


## Layout
Build the root project for the final firmware. components/ are shared source modules, not separate applications. tests/ contains only targeted diagnostics. tools/read_status.py is a read-only USB telemetry reader. The independent stop and driver timeout remain mandatory; default configuration inhibits motion.

## Historical code
`old_code/ultrasonic_1` and `old_code/ultrasonic_2` preserve the original sensor projects. They are not part of the root firmware build.

## ROS 2 integration boundary
The ESP32 uses native USB Serial/JTAG and the existing binary inbound command protocol and ASCII outbound telemetry, not native ROS topics or micro-ROS. The Raspberry Pi requires a bridge that subscribes to navigation velocity commands, converts m/s and rad/s to signed mm/s and mrad/s, handles explicit enable/reset and timeouts, and decodes status into ROS messages. This repository does not verify the Pi bridge or provide wheel encoder odometry. Sabertooth output is open loop. The DIST record preserves ultrasonic_2 format. The publisher must ignore non-DIST lines and expect the configured sensor count. The motor bridge and ultrasonic publisher must share a single serial-port owner; do not open competing readers.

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
