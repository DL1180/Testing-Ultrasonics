# Autonomous wheelchair — ESP32 firmware

## Start here

This is the firmware for our direct-wired XIAO ESP32-S3 Plus. The Raspberry Pi runs ROS 2 and plans the route. The ESP32 reads the ultrasonic sensors, checks safety conditions and sends motor commands to the Sabertooth 2x32.

There is **one final firmware** at the repository root. The tests are separate tools for checking hardware and software.

**Handoff status:** ready for initial commissioning, not validated for occupied use. Host unit tests pass for USB parsing, wheel-command conversion, and safety logic. The updated ESP32 build and hardware integration have not yet been verified. Motor movement is disabled in the default configuration. The team must verify the independent stop circuit, driver timeout, braking/holding, power system and motor calibration before powered motion. Never use software flags or DIP switches to bypass a failed safety check.

### What to do, in order

| Step | Task | Why |
|---|---|---|
| 1 | Install tools, clone and compile | Check the development environment and code |
| 2 | Check wiring, power and Sabertooth settings | Prevent hardware damage and unexpected motion |
| 3 | Flash final firmware and run stationary tests | Check sensors, driver feedback and USB in one upload |
| 4 | Run motor test and calibrate | Learn which motor is which and how it responds |
| 5 | Flash final firmware again; prove autonomous movement | Verify Pi commands, then Nav2 goal, then app destination |

The Sabertooth and sensor diagnostics are **optional**. Use them only if step 3 fails. You do not need to change Sabertooth DIP switches between tests.

## 1. Set up your computer

Use Ubuntu Linux or Ubuntu in WSL2 on Windows. VS Code is optional. The code uses C, ESP-IDF/FreeRTOS and PlatformIO (not Arduino). PlatformIO downloads the ESP-IDF toolchain for you.

| Setting | Value |
|---|---|
| Platform | espressif32 9.0.0 |
| Board definition | seeed_xiao_esp32s3, with 16 MB flash override for Plus |
| Pi ↔ ESP32 | USB Serial/JTAG |
| ESP32 ↔ Sabertooth | UART1, 9600 baud, 8N1 |
| ESP32 monitor | 115200 |

First time only, in Ubuntu:

```bash
sudo apt update
sudo apt install git python3 python3-venv pipx build-essential
pipx ensurepath
```

Close and reopen the terminal.

```bash
pipx install platformio
pio --version
cd ~
git clone https://github.com/DL1180/Testing-Ultrasonics.git
cd Testing-Ultrasonics
```

If already cloned, run this instead:

```bash
cd ~/Testing-Ultrasonics
git status
git switch main
git pull --ff-only
```

Save any local edits before pulling. If using VS Code, run `code .` or open the folder manually.

### Compile before connecting hardware

```bash
python3 tests/run_unit_tests.py
pio run
```

The first command checks USB command parsing, wheel-command calculations, safety logic and explicit stop/rearm on the computer. It uses temporary test values, not the wheelchair's real calibration. Expect all host unit tests to pass. The second command builds the full ESP32 firmware. Expect SUCCESS. Fix failures before continuing.

### Connect the ESP32

Use a data-capable USB cable to connect the XIAO to your development computer.

**WSL only:** install usbipd-win on Windows if needed. In Administrator PowerShell:

```powershell
usbipd list
usbipd bind --busid X-X
```

Replace X-X with the XIAO's actual BUSID. Bind only if not already shared. With Ubuntu running, in PowerShell:

```powershell
usbipd attach --wsl --busid X-X
```

Native Linux and the Pi do not need usbipd. In Ubuntu:

```bash
pio device list
ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null
export PORT=/dev/ttyACM0
```

Use the actual ESP32 port. Repeat the export in a new terminal. If several devices appear, unplug/replug the XIAO to identify its port. Do not confuse the Sabertooth's own USB port with the ESP32.

### The three PlatformIO commands

| Command | What it does |
|---|---|
| `pio run` | Compile the project in your current directory |
| `pio run -t upload --upload-port "$PORT"` | Flash the compiled program onto the ESP32 |
| `pio device monitor --port "$PORT"` | View serial output (and type test commands where supported) |

Flashing replaces the program currently running on the ESP32. It does not delete your source files. After flashing a standalone test, you must flash the root firmware again to return to autonomous operation. Close the monitor with Ctrl+C (or Ctrl+] if needed) before another upload. Only one program should open the serial port at a time.

## 2. Hardware setup

Keep motor power disconnected while wiring or flashing. For stationary driver feedback, the Sabertooth can be powered in a verified bench configuration with the motor leads disconnected. Check the battery, buck converter, common ground, fuses, current limits and signal levels. Confirm battery/BMS series and regenerative-current compatibility. No occupied testing.

### GPIO wiring

The motor UART now uses D0/D1 (GPIO1/2), which the board owner reports are working. Do not connect ultrasonics to these pins. US1, US2 and US3 correspond to DIST0, DIST1 and DIST2. To troubleshoot intermittent Sensor 2 readings, US2 now uses GPIO6/7 (D5/D8); the former US2 pair GPIO4/5 (D3/D4) is reserved for optional US3. Confirm their physical positions with the ROS teammate. The firmware supports 1–3 sensors on this wiring plan. Before motion, validate the coverage of the installed sensors and the other safety prerequisites. The board owner has reported successful serial feedback and bench motor response on GPIO1/2. Repeat the final firmware checks below; those bench results do not prove integrated autonomous movement.

| Device | Signal | XIAO pin | GPIO |
|---|---|---|---|
| US1 | TRIG / ECHO | D10 / D9 | 9 / 8 |
| US2 | TRIG / ECHO | D5 / D8 | 6 / 7 |
| US3 (optional) | TRIG / ECHO | D3 / D4 | 4 / 5 |
| Sabertooth | S1 (driver RX) | D0 (ESP TX) | 1 |
| Sabertooth | S2 (driver TX) | D1 (ESP RX) | 2 |
| Sabertooth | 0V | GND | — |
| Raspberry Pi | USB data | USB-C | native USB |
| Spare | Leave unused (strapping pin) | D2 | 3 |
| Unused | Previous UART pins; condition unverified | D6 / D7 | 43 / 44 |

Each HC-SR04 needs regulated 5 V and common ground. For ECHO, use a verified divider: 10 kΩ from ECHO to ESP input, 15 kΩ from input to ground (nominal 3.0 V for 5 V input). Verify the TRIG input accepts 3.3 V. Check Sabertooth S2 voltage and use compatible level translation if needed. Do not connect the Sabertooth's 5 V output to the USB-powered XIAO. Avoid backfeeding power supplies. Use secure, insulated wiring.

### Sabertooth DIP switches — set once

Check the actual ON marking. Set with motor power disconnected.

| Switch | Position | Reason |
|---|---|---|
| 1 | OFF | Serial mode |
| 2 | OFF | Serial mode |
| 3 | OFF | Battery operation; verify chemistry and protection settings |
| 4 | ON | Packet and plain-text serial |
| 5 | ON | Packet address 128 |
| 6 | OFF | Hardware emergency-stop inputs enabled |

**Do not change the switches when changing firmware.** Switch 4 lets the Sabertooth accept both the four-byte legacy motor packets and plain-text feedback queries. The ESP32 uses both. Loopback is an ESP32-only diagnostic; disconnect the Sabertooth for that test.

Switch 6 OFF means A1/A2 are active-low stop inputs. Floating inputs inhibit their motor channels. A verified independent stop circuit must control these inputs for powered testing. Do not jumper them permanently or switch off protection to get movement. No mechanical brake control is implemented in this firmware.

### DEScribe — already configured

We previously configured the Sabertooth using DEScribe. You do **not** need to configure it again before each test or when switching to the final firmware.

These are the last recorded settings (December 15, 2026), provided for reference:

| Setting | Recorded value |
|---|---|
| Baud rate | 9600 |
| Serial timeout | 0.25 s (250 ms) |
| Plain-text motor addresses | M1 = 1, M2 = 2 |
| Line sharing | Disabled |
| Signal inversion | Disabled |
| Operating mode | Packet / Plain Text Serial |
| DIP switches 1–6 | OFF, OFF, OFF, ON, ON, OFF |
| Standard packet address used by firmware | 128 |

DEScribe also reported 27.1 V during a previous powered check. That was a measurement, not a voltage setting.

Only reopen DEScribe if communication fails, settings were changed, or the driver was replaced. The above values are from the previous configuration session, not a new readback of the physical driver. The exact saved battery/current limits and ramp/braking settings are not documented here. Confirm them against the actual batteries and motors before powered motion. Confirm the driver really stops on loss of serial commands. Do not reset the driver or change the DIP switches just to run a different ESP32 program.

Reference: [Sabertooth 2x32 manual](https://www.dimensionengineering.com/datasheets/Sabertooth2x32.pdf), pp. 22–27 and 42–43 (serial mode, feedback, packets and DEScribe). [Seeed XIAO documentation](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/).

## 3. Stationary tests — use final firmware

These tests combine sensors, driver feedback and USB. They do not require ROS or moving motors.

Edit `main/config.h`:

```c
#define INSTALLED_SENSORS 3
#define HARDWARE_COMMISSIONED 0
```

Set the count to 1–3, matching the first N sensors in the wiring table. Leave the commissioning flag disabled. In `components/drive_control/drive_config.h`, keep ENABLE_MOTOR_OUTPUT at 0.

```bash
cd ~/Testing-Ultrasonics
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

**Check sensors:** expect separate lines such as `DIST0,0.350`, `DIST1,0.620` and `DIST2,1.250`. Each distance is in meters. The index identifies the sensor, starting at 0; -1.000 means invalid. Move a target to measured distances. Check the corresponding index, interference and missing readings. Three sensors refresh individually at about 5.1 Hz maximum; the 10 Hz output can repeat values.

**Check driver:** inspect STATUS records (format below). Feedback mask 31 means all five readings are valid. Compare voltage, current and temperature against reference instruments or DEScribe. Zero values with an invalid mask are not measurements. Startup timeout and inhibit flags are expected with no Pi commands.

**Check USB:** close the monitor and run from the repository root:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install pyserial
python tests/test_usb.py "$PORT" --motors-disconnected
```

Expect PASS for indexed DIST records, valid zero commands, malformed/non-finite command rejection, timeout and RESET parsing. The test defaults to three sensors; use `--sensors 1` or `--sensors 2` if the firmware was built for fewer. This script never sends ARM or a nonzero command. It does not prove physical movement or successful arming. For read-only telemetry later, run `python tools/read_status.py "$PORT"`. Close the reader before ROS uses the port.

If all checks pass, skip the following diagnostics. If one fails, fix it before moving on.

### Optional: Sabertooth communication diagnostic

Use when STATUS feedback is missing or when first checking the new UART wiring. In `tests/sabertooth/main/diagnostic_config.h`, select:

| Mode | Purpose |
|---|---|
| 0 (default) | Print parsed battery, current and temperature values. Expect values instead of NA. |
| 1 | Show raw battery query reply and hex bytes. RX=0 means no reply. |
| 2 | Check ESP32 UART alone using configurable loopback pins. Expect TX=10 RX=10 and PASS. |

Modes 0 and 1 use the same D0 (TX/GPIO1) and D1 (RX/GPIO2) as the root firmware. Keep motor leads disconnected and use verified driver power/wiring. Start with mode 0 to verify both-way communication with the Sabertooth.

```bash
cd ~/Testing-Ultrasonics/tests/sabertooth
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

If mode 0 shows NA, try mode 1, then mode 2 if no raw reply. For mode 2, completely disconnect the driver, motor supply and sensors; unplug USB while wiring. Check jumper continuity with power off, then connect D0 directly to D1 and USB-power the ESP32. The default LOOPBACK_TX_GPIO and LOOPBACK_RX_GPIO match the final UART, and LOOPBACK_INTERNAL=0 requires the physical jumper. Set LOOPBACK_INTERNAL=1 and remove the jumper for an internal UART test if needed. The startup banner identifies the test pins and loopback type. Internal loopback does not test the external GPIOs. Remove the jumper before reconnecting the driver and restore mode 0 to check feedback. Recompile and flash after changing mode; save raw output for troubleshooting. A loopback pass does not prove driver communication.

### Optional: Ultrasonic diagnostic

Use only if DIST is incorrect in the root firmware. It uses the same sensor count in main/config.h.

```bash
cd ~/Testing-Ultrasonics/tests/multi_sensor
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

Compare readings with known distances and check sensor indexes. Power down before changing sensor wiring. Reflash the root firmware after any optional test and repeat stationary checks.

## 4. Once the motors are connected

Do this after the stationary tests pass. The purpose is to identify the motor channels and forward direction without needing ROS.

### Before applying motor power

1. Isolate battery power. Connect each brushed motor to its own Sabertooth output pair (M1A/M1B and M2A/M2B) according to the verified wiring plan. Record which wheel is connected to each channel.
2. If testing detached motors, secure the motor housings to a suitable fixture and keep the shafts and couplings clear. If mounted on the wheelchair instead, securely raise the drive wheels. Keep the wheelchair unoccupied and clear of people.
3. Confirm the independent stop circuit, driver timeout, motor ratings, battery protection and braking/holding arrangements with the responsible qualified team member. If any are missing, stop here. A zero motor command is not a holding brake.
4. Leave the Sabertooth DIP switches and DEScribe settings unchanged. The motor test uses the same serial settings as the feedback test.

### Flash the motor test

With motor power isolated, close the previous monitor. Run:

```bash
cd ~/Testing-Ultrasonics/tests/motor_motion
pio run
pio run -t upload --upload-port "$PORT"
pio device monitor --port "$PORT"
```

This loads the bench test, not the autonomous firmware. The default BENCH_MOTION_VERIFIED=0 in tests/motor_motion/main/main.c keeps motion disabled. The qualified team member must approve the bench configuration after verifying the prerequisites. Rebuild and flash after any approved edit. Never use the flag to work around a failed safety check.

### First movement — approved secured unloaded-motor or lifted-wheel bench test only

The test accepts single characters in the serial monitor. It starts at zero. The menu is printed once on startup. If missed, isolate motor power before resetting the ESP32.

| Key | Meaning |
|---|---|
| a | Arm a single request for one second |
| 1 / 2 | M1 positive / negative |
| 3 / 4 | M2 positive / negative |
| x | Request zero output |
| ? | Request zero output, disarm and print status |

The monitor reports ARMED, ACCEPTED or REJECTED. `enable=0` means the bench interlock is active; `arm_valid=0` means the arm request expired or was not made; `feedback=31/31` means all five driver readings are fresh and valid; `fault=1` means a UART write fault has latched. An ACCEPTED message confirms only the ESP32 accepted the requested motor output, not actual movement. If accepted but no movement occurs, isolate motor power and check the driver hardware stop inputs, power, wiring and motor setup rather than increasing output blindly. The `?` key provides status without requesting movement.

After qualified approval, use the independent stop circuit and the commissioned bench test under supervision. Test one channel at a time. Each request requires a fresh arm. The test sends a nominal 300 ms pulse at an intentionally small command magnitude of 3/127 (previously 8/127), then requests zero. This is open-loop output, not a measured or guaranteed speed; a motor may not start at this setting. Do not increase it to bypass a fault or missing protection. Valid driver feedback is required. Record whether the correct motor responds and its directional polarity; verify actual wheel direction again after installation. If a motor or wheel moves unexpectedly or fails to stop, use the independent stop, isolate power and investigate. The x key is not an independent emergency stop.

Do not run these keys in the final firmware; it accepts ASCII wheel commands from the Pi instead. There is no need to change DIP switches between the two programs.

### Optional alternative bench test — teammate's M commands

Use this **instead of** the single-character motor bench test if you need to check the partner's serial instructions. It is one alternative source file (`tests/motor_motion/main/partner_commands.c`) compiled in the existing motor_motion project. It does not change the final firmware, require ROS or use ultrasonic sensors. The original keyboard test remains the default environment.

With motor power isolated, build and flash the alternative:

```bash
cd ~/Testing-Ultrasonics/tests/motor_motion
pio run -e partner_commands
pio run -e partner_commands -t upload --upload-port "$PORT"
pio device monitor --port "$PORT" --filter send_on_enter
```

If PORT is not already set, identify the USB port with `pio device list`. This monitor filter sends the complete line when Enter is pressed.

Initially keep BENCH_MOTION_VERIFIED at 0 in partner_commands.c. Expect MOTION INHIBITED and check that ARM/M requests are rejected with the motors stationary. Before any powered bench motion, complete the independent stop, driver timeout, power, braking and fixturing checks in section 4 with the qualified team member. After approval only, use the approved bench configuration, rebuild and flash. The test also requires feedback mask 31/31 and a positive reported battery voltage; zero battery voltage or missing feedback inhibits movement.

For an approved secured bench test, type ARM and press Enter, then enter one line within 10 seconds (stationary while waiting):

| Command | Expected request |
|---|---|
| M:0.3,0 | M1 positive, M2 zero |
| M:-0.3,0 | M1 negative, M2 zero |
| M:0,0.3 | M1 zero, M2 positive |
| M:0,-0.3 | M1 zero, M2 negative |
| M:0.3,0.3 | Both positive |
| M:0,0 | Zero and disarm |
| STOP | Zero and disarm |

Rearm intentionally for each new test, after confirming it is safe and the previous pulse stopped. Positive test direction means the driver's positive polarity; verify and record the actual wheel forward direction. Do not change motor wiring while energized. This test accepts both line formats (M: and M,) using the actual production USB parser.

A single movement request ends when the 250 ms command watchdog expires. Repeated identical requests can maintain it only until the absolute 1.5 s session limit; changing the pair while active stops and disarms it. Values outside +/-0.300 are rejected and stop the session. The bench target scaling now matches the partner's formula: normalized request × MAX_POWER (0.30) × 127, rounded to an integer. The +/-0.300 request cap therefore limits the output to 11/127; this is not 30% of full driver output. This change does not add the partner's ramp or change the watchdog. Physical speed is not measured, and a short pulse may not start the motor. The final firmware retains its own commissioned output scaling. Do not increase output blindly. An ACCEPTED line proves the software accepted the command; visible rotation and measured physical stopping must be checked separately. If a motor moves unexpectedly, use the independent stop and isolate motor power.

**Longer single bench trial (optional).** If a 250 ms request is too short to observe, close the serial monitor and use the same flashed, approved partner bench firmware. The following host helper sends the same request about 10 times per second for one bounded trial (roughly 1.35 seconds through watchdog expiry). It requests operator confirmation, validates the bench replies, and never rearms automatically. It leaves the 250 ms firmware watchdog and 1.5 s absolute cap unchanged:

```bash
cd ~/Testing-Ultrasonics
python3 tests/partner_bench_pulse.py /dev/ttyACM0 --motor 1
```

Use the actual port if different. Python requires pyserial (same dependency as the stationary USB test). Choose `--reverse` for negative direction or `--motor 2` for the other channel, only in separately approved trials. Confirm physical stopping before proceeding. Ctrl+C requests STOP; the independent hardware stop remains required. This helper requires the updated 11/127 partner bench, not the final firmware. Do not use two serial readers simultaneously.

Do not use this test to drive the wheelchair, test a navigation goal, or bypass missing ultrasonic readings in the final code. The bench watchdog is a command timeout, not proof of physical stopping time. Once the bench test is finished, flash the root firmware again as in step 5A. The ROS node must use the final firmware's neutral-then-ARM sequence, not the bench ARM sequence.


### After the motor test

Record the results and obtain measured wheel track, representative wheel speed and stopping distance using an approved supervised calibration procedure. The short motor pulses alone cannot measure steady-state speed or loaded stopping behavior. Do not guess calibration values.

### What to fill in

In `components/drive_control/drive_config.h`:

| Parameter | What to record |
|---|---|
| WHEEL_SPACING_MM | Actual center-to-center distance between powered wheels |
| MOTOR1_IS_LEFT | 1 if M1 is left, 0 if right |
| MOTOR1_FORWARD_SIGN, MOTOR2_FORWARD_SIGN | +1 or -1 from physical direction tests |
| MOTOR_OUTPUT_LIMIT | Verified maximum command magnitude |
| LEFT_SPEED_AT_LIMIT_MMPS, RIGHT_SPEED_AT_LIMIT_MMPS | Measured wheel speed at that limit |
| MAX_LINEAR_MMPS, MAX_ANGULAR_MRADPS | Validated velocity limits |

In `components/safety/safety.h`, validate STOP_DISTANCE_M and CLEAR_DISTANCE_M against measured stopping distance and sensor latency. The current 2.0/2.2 m settings are provisional. Do not infer speed from nominal motor RPM. There is no encoder feedback, so speed is open loop.

ENABLE_MOTOR_OUTPUT and HARDWARE_COMMISSIONED remain 0 until the team completes the safety review and approves physical movement. Valid calibration, clear/valid sensors, all driver feedback, fresh commands and explicit rearm are also required. Do not use flags to bypass failed checks.

## 5. Prove autonomous movement — final firmware + Raspberry Pi

The goal is not just to spin the motors. The goal is to select a destination, have the Pi plan a route, and have the ESP32 execute the movement safely.

The ESP32 does not plan a route itself. Nav2 on the Pi plans and controls the route. The Pi teammate's motor-controller node converts navigation commands into normalized left/right wheel requests and sends them over USB. The ESP32 maps these to Sabertooth outputs, applies calibrated estimated speed limits and enforces its safety checks. The Sabertooth drives the motors.

### Step 5A — Return to the final firmware

After motor calibration, isolate motor power and close the serial monitor. Flash the root project again:

```bash
cd ~/Testing-Ultrasonics
pio run
pio run -t upload --upload-port "$PORT"
```

The bench-test keys no longer work. No DIP switch changes or repeated DEScribe configuration are needed. Keep output inhibited until qualified approval and all commissioning conditions in section 4 are satisfied.

### Step 5B — Check the Pi before moving

Connect the XIAO USB to the Pi. Identify its serial device again. The port on the Pi may differ from the port on the laptop.

On the Pi (ROS 2 Jazzy):
```bash
source /opt/ros/jazzy/setup.bash
ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null
ros2 node list
ros2 topic list -t
ros2 action list -t
```

Start the team's existing wheelchair bringup and serial bridge using its own launch instructions. Source the team's workspace overlay if required. This ESP32 repository does not contain that launch file or bridge. Obtain the exact package, launch command and map path from the Pi/ROS teammate. The ESP32 now matches their indexed distance records and normalized M commands; the Pi node must also implement the guarded neutral-then-ARM and STOP behavior in the ROS interface section before motion can work. Do not substitute a generic robot launch file.

With motor power isolated, verify the bridge is the only process accessing the ESP32 port. Check that it receives indexed DIST and STATUS, sends valid `M:0,0` commands, and converts navigation velocities into normalized left/right wheel requests. Verify it can intentionally stop, reset and arm according to the interface below. Check the actual command topic name and type (often /cmd_vel; confirm in the topic list):
```bash
ros2 topic info /cmd_vel -v
ros2 topic echo /cmd_vel
```

These commands inspect an existing topic; they do not cause movement. Substitute the real topic if different. Verify command publisher/subscriber connections. Check map, LiDAR scan, TF and odometry/localization sources. The ESP32 does not provide wheel encoder odometry; the Pi team must supply a working localization/odometry solution.

### Step 5C — Prove that the final firmware follows movement commands

This is different from the motor pulse test. The goal is to verify the complete Pi → ESP32 → Sabertooth → motors path.

Proceed only after the independent stop and holding/braking arrangements, calibration, power limits and fault responses have been validated by qualified personnel. Use an empty chair, supervised lifted wheels and a verified bridge. Confirm stopped startup, then perform the approved guarded command tests through the bridge.

| Test | Pass condition |
|---|---|
| Zero command | Both wheels remain stopped |
| Forward / reverse | Both wheels rotate in the correct physical direction |
| Left / right turn | Relative wheel directions/speeds are correct |
| Return to zero | Wheels stop as specified by the validated stopping procedure |
| Cancel / disconnect / obstacle or invalid sensor | Motion is inhibited, independent stop available, no unexpected restart |

Use the verified Pi bridge for movement requests, not the stationary test_usb.py script (it sends only zero commands and never ARM). The bench test proves motor channels; this step proves integrated motor control. A successful lifted-wheel test does not establish loaded performance. If anything fails, stop and diagnose; do not weaken interlocks.

### Step 5D — Prove navigation to a destination

Only after the supervised physical stopping and integrated motion checks pass, use a controlled, restricted test area with no occupant or bystanders and qualified supervision. Verify the actual map, localization, costmap, obstacle coverage, permitted speed and independent stop. Start with a short straight route before a turn or longer route.

1. Load the team's saved LiDAR map and launch localization and Nav2.
2. In RViz, confirm the chair is located correctly. Set the initial pose using 2D Pose Estimate if required by the localization setup.
3. Choose a nearby goal using Nav2 Goal. First verify the plan and command flow without motor power. Then conduct the approved unoccupied navigation trial.
4. Observe actual chair movement and compare it with the planned route. Confirm the chair stops at the goal. Record position error and any intervention.
5. Verify cancellation, obstacle response and controlled loss-of-command behavior in separate approved trials. Use a suitable test object, not a person. Do not resume automatically after a fault.
6. Repeat with a route involving a turn. Once RViz navigation passes, select the same saved destination in the wheelchair app and verify that it sends the goal, that Nav2 completes it, and that the app reports arrival.

Use the [Nav2 Jazzy documentation](https://docs.nav2.org/jazzy/) for the navigation interface. The Pi launch configuration and app commands must come from the team's actual project. This repo cannot establish their readiness.

### What counts as proof?

| Result | What it proves |
|---|---|
| Individual wheel responds | Motor driver and wiring work for that tested request |
| Both wheels respond to Pi commands | Integrated low-level motion works under the tested conditions |
| Nav2 reaches a goal without manual steering | Autonomous navigation demonstrated in that test area |
| App destination reaches goal and reports arrival | End-to-end project demo demonstrated |

Record each result separately. Do not call a motor pulse or a successful compile autonomous navigation. The final milestone requires a physical goal reached without manual steering, with stopping and fault handling verified. This is not certification for occupied use.

### ROS interface (partner-compatible USB protocol)

The Raspberry Pi owns one USB serial connection at 115200 baud. The ESP32 is not a native ROS node. The Pi teammate's node translates ROS messages to/from this serial interface. Only one process may open the port; publish received data to ROS topics rather than running two serial readers.

**Pi to ESP32:** Send newline-terminated ASCII. The left and right values are independent normalized requests, from -1.0 to +1.0. Positive means forward after motor orientation is calibrated. Both separators below are accepted:

```text
M:0,0
M:0.2,0.2
M,0.2,-0.2
```

These nonzero examples describe the protocol, not a procedure to energize the chair. Values represent fractions of the ESP32's commissioned MOTOR_OUTPUT_LIMIT, not measured wheel speed or a percentage of the driver's full capacity. Verified wheel orientation, measured calibration and safety limits are still required. Keep the default motion-inhibited configuration until commissioning is complete.

The Pi node must send fresh commands at least 10 Hz. A missing valid command for 250 ms, an invalid command, sensor/driver failure or obstacle latches motion off. Do not resend stale ROS commands. Ordinary M commands (including zero) cannot arm or clear a latch. `STOP` immediately requests zero and latches motion off; `M:0,0` requests zero but is not a replacement for STOP on cancellation/fault.

**Required Pi-side safety integration: one intentional ARM per operating session.** The partner's existing zero command now replaces the separate RESET step:

1. Send `STOP\n` on startup and keep all motor requests at zero. Confirm STATUS indicates latched/inhibited and the verified physical stop arrangements are available.
2. Following intentional operator approval to start or rearm, send fresh `M:0,0\n` requests at 10 Hz or faster. Wait for STATUS safety flag bit value 4 (neutral ready). The output remains inhibited. Stop the normal command stream briefly for the ARM exchange.
3. Send `ARM\n` separately within 250 ms of the last zero request. Confirm the latched/inhibited flags clear in STATUS; ARM alone never produces movement. If the state does not clear or commands become stale, send STOP and require renewed operator approval instead of automatically retrying.
4. Resume fresh M requests, initially zero. Normal forward/reverse/turn requests do not need another ARM. Send STOP on cancel, slip/fault, shutdown or loss of valid upstream commands. Do not resend stale upstream commands. After any latched stop or timeout, require new intentional operator approval and repeat the neutral/ARM sequence.

`RESET` remains accepted as the legacy alternative to the neutral request, but is no longer required. Neither a zero request nor a cleared fault automatically arms the chair. A zero request during an already armed session is a normal pause; it is not a latched safety stop.

Every command ends in a newline. The stationary USB test does not send ARM or nonzero commands; the host tests cover the software gate. The new protocol is not backward-compatible with the previous binary Pi command format.

**ESP32 to Pi:** The partner's indexed distance format is used. Example for three configured sensors:

```text
DIST0,0.350
DIST1,0.620
DIST2,1.250
STATUS,2,104,0,24500,31,245,0,0,25,25
```

Each DIST line contains one sensor index (0 through INSTALLED_SENSORS-1) and one distance in meters. Change INSTALLED_SENSORS in main/config.h to 1, 2 or 3 and match that count and physical locations in the ROS node. Invalid distance is -1.000; the Pi must treat it as invalid, not a clear path. This replaces the old single-line DIST format; archived ultrasonic programs are unchanged.

STATUS fields: mode, safety flags, fault flags, battery mV, feedback mask, battery in 0.1 V, M1/M2 current in 0.1 A, M1/M2 controller temperature in °C.

Safety bits: 1 obstacle, 2 invalid sensor, 4 neutral ready (legacy reset ready), 8 timeout, 16 no valid command/mode, 32 latched, 64 inhibited. Fault bits: 1 motor interface failure, 4 ultrasonic interface failure, 8 missing feedback. Feedback mask bits 0–4 correspond to the five readings; all valid = 31.

This interface does not add encoders or slip detection to the ESP32. The teammate's actual ROS node/encoder interface must be integrated and tested on the Pi. Until then wheel speed is an open-loop estimate, not feedback control.

## Where the code is

| Location | Purpose |
|---|---|
| main/main.c | Main loop; combines all modules |
| main/config.h | Sensor count and commissioning flag |
| components/comms | USB commands and telemetry |
| components/io_ultrasonic | Sensor measurements |
| components/io_sabertooth | Motor commands and feedback |
| components/drive_control | Left/right motor math and calibration |
| components/safety | Obstacle, invalid data and timeout checks |
| tests/ | Host tests, optional diagnostics, motor test |
| tools/read_status.py | Read-only USB monitor |
| old_code/ | Original ultrasonic_1 and ultrasonic_2; reference only |

## Common problems

| Problem | What to do |
|---|---|
| pio not found | Reopen terminal after pipx ensurepath |
| No serial port | Check data cable, WSL attachment, pio device list |
| Permission denied | Linux: sudo usermod -aG dialout "$USER"; log out/in |
| Port busy | Close monitor, Python or ROS reader; sudo fuser -v "$PORT" |
| Build failure | Save full error; try pio run -t clean then pio run |
| Wrong program running | Flash from the correct directory; root is final firmware |
| Motors do not move | Check inhibition, calibration, feedback and stop circuit; do not disable protection |

## Handoff checklist

- [ ] Host unit tests pass and root firmware compiles.
- [ ] Wiring, driver settings, independent stop and timeout verified.
- [ ] DIST, STATUS and stationary USB tests pass.
- [ ] Motor channel/direction and calibration recorded.
- [ ] Root firmware re-flashed after tests.
- [ ] Guarded integrated motion, fault responses and stopping verified.
- [ ] Pi bridge verified; unoccupied Nav2 straight route and turn demonstrated.
- [ ] App destination selection and arrival verified.

Keep measured results with the team. The host tests do not test the full main loop, stale sensor acquisition or physical braking. No build, successful physical movement or safety certification is claimed by this README.
