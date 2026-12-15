# Autonomous firmware — commissioning candidate

This application is the fixed integration structure for the direct-wired wheelchair. The original backup_firmware and all historical tests remain unchanged. Pi uses native USB, not GPIO UART. The Pi performs localization, planning and navigation; this application executes velocity requests. Four sensors are configured by default; set INSTALLED_SENSORS to the installed number only after verifying coverage. See the root README for the wiring, driver settings, protocol and first-time PlatformIO installation. Its stationary-only statements refer to backup_firmware.

## Build
From repository root:
```bash
cd autonomous_firmware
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
4. tests/single_sensor, dual_sensor, multi_sensor: verify all installed channels at measured distances, invalid/no echo, crosstalk, and coverage. Four sensors use eight GPIOs; per-channel update ~3.85 Hz maximum. Thresholds in safety.h are provisional; determine from measured stopping distance including sensing latency.
5. tests/motor_motion: independent, manually requested, time-limited single-channel pulses. Starts inhibited. With no occupant, securely elevated wheels, independent stop, validated driver timeout, qualified supervision and verified power system, commission the bench test. USB command a arms a single pulse, 1/2 selects M1 positive/negative, 3/4 M2 positive/negative, x stops. Each pulse lasts at most 300 ms nominal; hardware timeout required if firmware hangs. No automatic cycle. Record physical motor channel, forward signs and measured wheel speeds. Do not infer loaded speed from unloaded measurements. A separate supervised unloaded calibration at the chosen command limit is required; this brief pulse test does not establish steady speed.
6. backup_firmware: verify integrated stationary data, timeout, unplugged sensor, telemetry. No movement.
7. autonomous_firmware: first test with motor power disconnected; verify command protocol and stop status. After qualified commissioning only, repeat with wheels lifted and independently guarded. Test loss of Pi, obstacle, reset, invalid data, driver disconnect, E-stop and power loss. No occupied testing until system safety review.

## Values to measure (not guesses)
- WHEEL_SPACING_MM: center-to-center powered wheel track.
- MOTOR1_IS_LEFT, MOTOR1_FORWARD_SIGN, MOTOR2_FORWARD_SIGN: actual channel and polarity.
- LEFT_SPEED_AT_LIMIT_MMPS and RIGHT_SPEED_AT_LIMIT_MMPS: measured speed at configured MOTOR_OUTPUT_LIMIT.
- MAX_LINEAR_MMPS, MAX_ANGULAR_MRADPS and stopping thresholds: validated operating envelope.
- INSTALLED_SENSORS: actual count, placement and coverage.
- ENABLE_MOTOR_OUTPUT and HARDWARE_COMMISSIONED default to zero. They are commissioning declarations, not fixes for failed tests. No change to module structure is needed to record calibration.
- Battery BMS series/regen capability, fuse and disconnect ratings, brake/holding and independent stop must be verified by qualified personnel. No mechanical brake output is implemented.

## Pi protocol
Existing AA TYPE LENGTH PAYLOAD XOR format unchanged. Send type 01 version 1 mode 2, signed mm/s and mrad/s. Flags bit0 enable, bit1 reset. For explicit rearm after healthy state: send disabled zero reset (flags 2), then enabled zero (flags 1), then fresh commands at 10 Hz or faster; timeout 250 ms. Do not batch reset and enable into one poll. Send disabled zero on navigation cancellation. The Pi must not continually resend stale velocity. Status type 04 unchanged. A full ROS bridge and localization stack are outside this ESP32 repository and must be validated against this protocol.

## References
https://www.dimensionengineering.com/datasheets/Sabertooth2x32.pdf
https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/
