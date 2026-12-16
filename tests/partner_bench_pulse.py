#!/usr/bin/env python3
"""One approved, secured bench trial; use only with partner_commands firmware.

No automatic rearm, no continuous loop, no changes to ESP32 watchdog or limits.
"""
import argparse
import time
import sys

PERIOD_S = 0.100
PULSES = 12  # ~1.1 s between first/last command, then watchdog; 1.5 s ESP cap.

class BenchError(Exception):
    pass

class Lines:
    def __init__(self, port):
        self.port = port
        self.pending = bytearray()

    def next(self, deadline):
        while True:
            end = self.pending.find(b"\n")
            if end >= 0:
                line = bytes(self.pending[:end]).decode("ascii", errors="replace").strip()
                del self.pending[:end + 1]
                if line:
                    print(line, flush=True)
                    return line
            if time.monotonic() >= deadline:
                return None
            data = self.port.read(min(256, self.port.in_waiting or 1))
            self.pending.extend(data)
            if len(self.pending) > 512:
                raise BenchError("Overlong or incomplete reply")

def wait_for(lines, expected, deadline):
    while True:
        reply = lines.next(deadline)
        if reply is None:
            raise BenchError("Expected reply not received: " + expected)
        if reply == expected:
            return
        if reply.startswith(("STOP requested", "REJECTED", "INHIBITED", "FAULT",
                             "MOTION INHIBITED", "ACCEPTED", "ARMED")):
            raise BenchError("Unexpected bench status: " + reply)

def watch_until(lines, deadline):
    while True:
        reply = lines.next(deadline)
        if reply is None:
            return
        if reply.startswith(("STOP requested", "REJECTED", "INHIBITED",
                             "FAULT", "MOTION INHIBITED")):
            raise BenchError("Bench stopped; will not rearm: " + reply)

def send(port, text):
    data = (text + "\n").encode("ascii")
    if port.write(data) != len(data):
        raise BenchError("Incomplete serial write")

def trial(port, lines, left, right):
    # STOP acknowledgement is distinctive to the partner bench, not final firmware.
    send(port, "STOP")
    wait_for(lines, "STOP requested; disarmed.", time.monotonic()+1.0)
    if input("Verified independent stop, secured unloaded bench and approval for 11/127? Type RUN to begin one trial: ").strip() != "RUN":
        print("Cancelled; no motion request sent.")
        return False
    send(port, "ARM")
    wait_for(lines, "ARMED for first command (10s); motion still zero.", time.monotonic()+1.0)

    command = f"M:{left:.3f},{right:.3f}"
    expected = f"ACCEPTED M1={round(left*0.30*127)} M2={round(right*0.30*127)}; watchdog 250ms"
    start = time.monotonic()
    for i in range(PULSES):
        due = start + i*PERIOD_S
        if time.monotonic() < due:
            watch_until(lines, due)
        if time.monotonic() > due + 0.05:
            raise BenchError("Host timing delayed; stopping rather than sending stale commands")
        send(port, command)
        wait_for(lines, expected, due+PERIOD_S)
    print("No further M requests. Waiting for ESP32 watchdog...", flush=True)
    wait_for(lines, "STOP requested: watchdog; disarmed.", time.monotonic()+0.45)
    print("PASS: software watchdog reported disarm. Check actual motor rotation and physical stop.")
    return True

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="ESP32 USB port, usually /dev/ttyACM0")
    parser.add_argument("--motor", choices=("1","2","both"), default="1")
    parser.add_argument("--reverse", action="store_true", help="Negative driver direction")
    args = parser.parse_args()
    import serial
    request = -0.3 if args.reverse else 0.3
    left = request if args.motor in ("1","both") else 0.0
    right = request if args.motor in ("2","both") else 0.0
    port = serial.Serial(port=None, baudrate=115200, timeout=0.015, write_timeout=0.1)
    port.dtr = False
    port.rts = False
    port.port = args.port
    try:
        port.open()
        # Allow startup messages to settle if opening USB resets the board.
        time.sleep(0.7)
        port.reset_input_buffer()
        trial(port, Lines(port), left, right)
    except (BenchError, serial.SerialException, KeyboardInterrupt, EOFError) as exc:
        print(f"STOP: {exc}. If motion persists, use the independent hardware stop.", file=sys.stderr)
        return 1
    finally:
        if port.is_open:
            try:
                send(port, "STOP")
            except (BenchError, serial.SerialException):
                print("Unable to send STOP. Use the independent hardware stop and isolate power.", file=sys.stderr)
            finally:
                port.close()
    return 0

if __name__ == "__main__":
    sys.exit(main())
