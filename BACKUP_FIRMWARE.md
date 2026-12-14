# Wheelchair backup firmware (development)

This repository preserves the original `ultrasonic_1/` and `ultrasonic_2/` projects **unchanged**. New firmware is added in separate directories. The source repository `DL1180/ESP32` is not modified.

## Projects

| Directory | Purpose | Output |
| --- | --- | --- |
| `ultrasonic_1/` | Original single-sensor test | Original code unchanged |
| `ultrasonic_2/` | Original dual-sensor test | Original code unchanged |
| `tests/single_sensor/` | One sensor using the shared interrupt-driven driver | `DIST,0.350` |
| `tests/dual_sensor/` | Two sensors using the same driver | `DIST,0.350,0.620` |
| `tests/sabertooth/` | Zero-command UART and read-only driver feedback | Diagnostic values or NA |
| `backup_firmware/` | Integrated USB + two sensors + Sabertooth + fail-closed safety | Type 0x04 binary telemetry |

All new projects are independent PlatformIO/ESP-IDF projects, with shared sources in `components/`. Open the desired project directory and run `pio run` to compile **without connecting the ESP32**. Upload and monitor require a connected board.

## Hardware

Development target: **Seeed XIAO ESP32-S3 Plus**. PlatformIO environment currently uses `board = seeed_xiao_esp32s3`, which **must be checked against the Plus board's actual flash/PSRAM configuration** before flashing. Pin mapping requires confirmation on the assembled board.

| Device | Signal | ESP32 GPIO / header pin |
| --- | --- | --- |
| Front ultrasonic 1 | TRIG | GPIO1 / D0 |
| Front ultrasonic 1 | ECHO | GPIO2 / D1 |
| Front ultrasonic 2 | TRIG | GPIO9 / D10 |
| Front ultrasonic 2 | ECHO | GPIO8 / D9 |
| Sabertooth S1 | ESP32 TX | GPIO43 / D6 |
| Sabertooth S2 | ESP32 RX | GPIO44 / D7 |
| Raspberry Pi | USB Serial/JTAG | USB |

Both ultrasonic sensors face forward; rear and side clearance is **unknown**. Each 5 V ECHO line needs a correctly wired **3.3 V level shifter / resistor divider** and a common ground. Do not connect a raw 5 V ECHO directly to an ESP32 input.

The shared ultrasonic driver supports 1 or 2 sensors; it triggers sensors sequentially with a 10 us pulse, at least 65 ms between triggers, 30 ms echo timeout, 0.02–4.00 m valid range, and a 1-second freshness limit. It uses interrupts instead of blocking for echoes.

## Motor and safety limitations

**Development firmware only; not ready for occupied or powered driving.** Motor movement is disabled in `drive_config.h`. `backup_firmware/src/main.c` additionally has no motor-unlock path and forces an unverified-physical-stop condition. It sends only zero-output motor commands and does **not** assume a zero command provides a mechanical holding brake. The stationary Sabertooth test also sends zero commands; keep motors physically disconnected for bench testing.

Manual joystick, deadman input, physical mode selector, independent E-stop, and verified driver safety timeout are not implemented in this backup design. Two front ultrasonic sensors cannot establish safe reverse/turning clearance. Obstacle thresholds 2.0 m stop and 2.2 m clear are provisional, not validated stopping distances. Before allowing movement: implement and validate emergency stop / power-loss behavior, motor calibration, proper electrical stopping/holding and regenerative-energy handling, safe limits, sensor coverage, and unoccupied testing.

## Pi protocol

USB Serial/JTAG carries the existing `0xAA` framed binary protocol at 115200 baud. Full status packet type `0x04` keeps its 55-byte payload and eight sensor slots for compatibility. Only the first **two** are populated; the other six are reported invalid (`65535`). Battery ADC and SOC are unavailable; Sabertooth voltage/current/temperature are queried when connected and configured to the expected serial mode.

Use `python3 backup_firmware/tools/read_status.py /dev/ttyACM0` with `pyserial` installed to view read-only telemetry. Close PlatformIO monitor before using the reader. **USB status packets do not mean the wheelchair is ready to drive.**

## Compilation

```bash
cd ~/Testing-Ultrasonics/tests/single_sensor && pio run
cd ~/Testing-Ultrasonics/tests/dual_sensor && pio run
cd ~/Testing-Ultrasonics/tests/sabertooth && pio run
cd ~/Testing-Ultrasonics/backup_firmware && pio run
```

The new directories have not been physically tested or verified by a full ESP-IDF/PlatformIO build here. Fix build errors before any flashing. The existing `ultrasonic_1` and `ultrasonic_2` are untouched.

## Source provenance

Motor, USB communication, and drive-control modules copied from `DL1180/ESP32` commit `9ea8e6a710c549738ba53a7b5c790845f19fc73e`; safety uses the same algorithm with a new two-sensor header; the direct GPIO ultrasonic module and test applications are new. No Arduino code is copied from the third-party multiple ultrasonic example.
