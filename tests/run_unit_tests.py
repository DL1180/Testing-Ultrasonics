"""Compile actual production C modules on Linux/WSL; no ESP32 required."""
from pathlib import Path
import subprocess
import tempfile
import os
ROOT = Path(__file__).resolve().parents[1]
DRIVE = ROOT / "components/drive_control"
SAFETY = ROOT / "components/safety"
US = ROOT / "components/io_ultrasonic"

def run():
    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        # Test-only configuration in temporary directory. Never modify firmware.
        (d / "esp_err.h").write_text("typedef int esp_err_t;\n")
        source = DRIVE / "drive_control.c"
        (d / "drive_control.c").write_text(source.read_text())
        config = (DRIVE / "drive_config.h").read_text()
        import re
        def build_drive(name, overrides, defines):
            cfg = config
            for key, val in overrides.items():
                cfg, n = re.subn(r"(?m)^#define " + key + r"\s+[^\n]+", f"#define {key} {val}", cfg)
                if n != 1:
                    raise RuntimeError(f"Missing configuration: {key}")
            (d / "drive_config.h").write_text(cfg)
            build(name, [d / "drive_control.c", ROOT / "tests/test_drive.c"], [d, DRIVE], defines)
        def build(name, sources, includes, defines=()):
            exe = d / name
            subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                            *["-I" + str(p) for p in includes], *defines,
                            *map(str, sources), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)
        build_drive("disabled", {"ENABLE_MOTOR_OUTPUT":0}, ["-DTEST_DISABLED"])
        fixture = {"ENABLE_MOTOR_OUTPUT":1, "WHEEL_SPACING_MM":500,
                   "MOTOR_OUTPUT_LIMIT":15, "LEFT_SPEED_AT_LIMIT_MMPS":200,
                   "RIGHT_SPEED_AT_LIMIT_MMPS":200, "MOTOR1_IS_LEFT":1,
                   "MOTOR1_FORWARD_SIGN":1, "MOTOR2_FORWARD_SIGN":1,
                   "MAX_LINEAR_MMPS":200, "MAX_ANGULAR_MRADPS":400,
                   "JOYSTICK_SPEED_MMPS":100,"JOYSTICK_TURN_MRADPS":200}
        build_drive("drive", fixture, [])
        build_drive("swapped", {**fixture, "MOTOR1_IS_LEFT":0, "MOTOR1_FORWARD_SIGN":-1}, ["-DTEST_SWAPPED"])
        build_drive("invalid_calibration", {**fixture, "LEFT_SPEED_AT_LIMIT_MMPS":0}, ["-DTEST_DISABLED"])
        build("safety", [SAFETY/"safety.c", ROOT/"tests/test_safety.c"], [d, SAFETY, US])
    print("All host unit test executables passed.")

if __name__ == "__main__":
    run()
