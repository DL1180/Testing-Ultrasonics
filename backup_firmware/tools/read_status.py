"""Read-only USB telemetry for the backup firmware; never sends motor commands."""
import struct
import sys
import serial

FORMAT = struct.Struct("<4BH8H8H2H3B5h")
assert FORMAT.size == 55

def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
    with serial.Serial(port, 115200, timeout=1) as ser:
        while True:
            if ser.read(1) != b"\xaa":
                continue
            header = ser.read(2)
            if len(header) != 2:
                continue
            packet = ser.read(header[1] + 1)
            if len(packet) != header[1] + 1:
                continue
            checksum = 0xaa
            for byte in header + packet[:-1]:
                checksum ^= byte
            if checksum != packet[-1] or header != bytes((4, FORMAT.size)):
                continue
            fields = FORMAT.unpack(packet[:-1])
            if fields[0] != 1:
                continue
            sensors = " ".join(
                f"US{i+1}={distance / 1000:.3f} m" if distance != 65535
                else f"US{i+1}=INVALID"
                for i, distance in enumerate(fields[5:7])
            )
            labels = ("battery V", "M1 A", "M2 A", "M1 C", "M2 C")
            feedback = " ".join(
                f"{label}={fields[26+i]/(10 if i < 3 else 1):.1f}"
                if fields[25] & (1 << i) else f"{label}=NA"
                for i, label in enumerate(labels)
            )
            print(f"{sensors} | {feedback} | safety=0x{fields[2]:02x} "
                  f"fault=0x{fields[3]:02x} | physical controls unconfigured",
                  flush=True)

if __name__ == "__main__":
    main()
