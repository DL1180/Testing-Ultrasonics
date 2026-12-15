"""Stationary USB protocol test. No enable or nonzero velocity commands."""
import argparse
import struct
import time
import serial

TIMEOUT = 1 << 3
LATCHED = 1 << 5
INHIBITED = 1 << 6

def packet(version=1, mode=2, flags=0, corrupt=False):
    body = bytes([0xAA, 1, 7]) + struct.pack("<BBBhh", version, mode, flags, 0, 0)
    check = 0
    for byte in body:
        check ^= byte
    return body + bytes([check ^ int(corrupt)])

def observe(ser, duration, send=None):
    end = time.monotonic() + duration
    next_tx = 0
    states = []
    while time.monotonic() < end:
        if send is not None and time.monotonic() >= next_tx:
            ser.write(send)
            next_tx = time.monotonic() + 0.08
        raw = ser.readline(256)
        if not raw.endswith(b"\n"):
            continue
        try:
            parts = raw.decode("ascii").strip().split(",")
            if parts[0] == "STATUS" and len(parts) == 11:
                states.append(int(parts[2]))
        except (UnicodeError, ValueError):
            continue
    if not states:
        raise AssertionError("No STATUS records: check firmware, cable and port")
    if not all(s & INHIBITED and s & LATCHED for s in states):
        raise AssertionError("Unexpected non-inhibited/unlatched state")
    return states[-1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--motors-disconnected", action="store_true", required=True,
                        help="Confirm motor power disconnected and no other serial owner")
    args = parser.parse_args()
    with serial.Serial(args.port,115200,timeout=0.03,write_timeout=1) as ser:
        try:
            assert observe(ser,0.8) & TIMEOUT, "Startup/no-command timeout missing"
            print("PASS no-command timeout")
            assert not observe(ser,0.8,packet()) & TIMEOUT, "Valid disabled command not received"
            print("PASS valid disabled packets")
            assert observe(ser,0.8,packet(corrupt=True)) & TIMEOUT, "Bad checksum refreshed timeout"
            print("PASS corrupt checksum rejected (timeout)")
            assert not observe(ser,0.8,packet()) & TIMEOUT
            assert observe(ser,0.8,packet(version=99)) & TIMEOUT, "Invalid version accepted"
            print("PASS invalid version rejected")
            assert not observe(ser,0.8,packet()) & TIMEOUT
            assert observe(ser,0.8) & TIMEOUT, "Timeout not reported"
            print("PASS communication loss")
            assert not observe(ser,0.8,packet(flags=2)) & TIMEOUT
            print("PASS disabled neutral reset accepted; still inhibited")
        finally:
            ser.write(packet())
    print("PASS stationary USB checks. Full successful rearm and motor stopping require separate guarded integration tests.")

if __name__ == "__main__":
    main()
