"""Stationary USB protocol test: no ARM or nonzero motor requests."""
import argparse
import re
import time
import serial

TIMEOUT = 1 << 3
LATCHED = 1 << 5
INHIBITED = 1 << 6

def observe(ser, duration, send=None, sensor_count=None):
    end = time.monotonic() + duration
    next_tx = 0
    states = []
    sensors = set()
    while time.monotonic() < end:
        if send is not None and time.monotonic() >= next_tx:
            ser.write(send)
            next_tx = time.monotonic() + 0.08
        raw = ser.readline(256)
        if not raw.endswith(b"\n"):
            continue
        try:
            line = raw.decode("ascii").strip()
            parts = line.split(",")
            if parts[0] == "STATUS" and len(parts) == 11:
                states.append(int(parts[2]))
            elif re.fullmatch(r"DIST[0-9]+", parts[0]) and len(parts) == 2:
                idx = int(parts[0][4:])
                d = float(parts[1])
                assert d == -1.0 or 0.02 <= d <= 4.0, "Invalid distance encoding"
                sensors.add(idx)
        except (UnicodeError, ValueError):
            continue
    if not states:
        raise AssertionError("No STATUS records: check firmware, cable and port")
    if not all(s & INHIBITED and s & LATCHED for s in states):
        raise AssertionError("Unexpected non-inhibited/unlatched state")
    if sensor_count is not None:
        assert sensors == set(range(sensor_count)), f"Unexpected DIST indexes: {sensors}"
    return states[-1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--sensors", type=int, choices=range(1,4), default=3)
    parser.add_argument("--motors-disconnected", action="store_true", required=True,
                        help="Confirm motor leads disconnected and no other USB serial owner")
    args = parser.parse_args()
    with serial.Serial(args.port,115200,timeout=0.03,write_timeout=1) as ser:
        try:
            # First force a latched stop, then observe no traffic/timeout.
            ser.write(b"STOP\n")
            assert observe(ser,0.8,sensor_count=args.sensors) & TIMEOUT
            print("PASS indexed distances, STATUS, no-command timeout")
            assert not observe(ser,0.8,b"M:0,0\n") & TIMEOUT
            print("PASS valid zero command (still inhibited)")
            assert not observe(ser,0.8,b"M,0.000,0.000\r\n") & TIMEOUT
            print("PASS alternate comma format")
            assert observe(ser,0.8,b"M:0,\n") & TIMEOUT
            print("PASS malformed command rejected")
            assert not observe(ser,0.8,b"M:0,0\n") & TIMEOUT
            assert observe(ser,0.8,b"M:NaN,0\n") & TIMEOUT
            print("PASS non-finite command rejected")
            assert not observe(ser,0.8,b"M:0,0\n") & TIMEOUT
            assert observe(ser,0.8) & TIMEOUT
            print("PASS communication loss")
            assert not observe(ser,0.8,b"RESET\n") & TIMEOUT
            print("PASS RESET parsed; still inhibited")
        finally:
            ser.write(b"STOP\n")
    print("PASS stationary USB checks. No ARM or physical motion tested.")

if __name__ == "__main__":
    main()
