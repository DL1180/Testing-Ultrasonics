"""Read-only ASCII USB telemetry; no motor commands."""
import sys
import serial

def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
    with serial.Serial(port, 115200, timeout=1) as ser:
        while True:
            raw = ser.readline(256)
            if not raw.endswith(b"\n"):
                continue
            try:
                line = raw.decode("ascii").strip()
            except UnicodeDecodeError:
                continue
            if line.startswith(("DIST0,", "DIST1,", "DIST2,", "STATUS,")):
                print(line, flush=True)

if __name__ == "__main__":
    main()
