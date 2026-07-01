"""PC-side Voltronic/Axpert inverter emulator.

Listens on a COM port at 2400 8N1 (same as the ESP32's UART2), responds to
QPIGS/QPIRI/QPIWS/QMOD and control commands, so firmware can be tested
end-to-end through the real MAX3232 hardware without a physical inverter.
"""

from __future__ import annotations

import argparse
import sys
import time

import serial

from protocol import build_frame, strip_crc
from state import InverterState, scenario, SCENARIO_NAMES
from commands import build_response

BAUD = 2400
FAULT_MODES = ["none", "timeout", "garbage", "bad-crc"]


def log(direction: str, data: bytes) -> None:
    ts = time.strftime("%H:%M:%S")
    hexdump = " ".join(f"{b:02x}" for b in data)
    print(f"[{ts}] {direction} {data!r}  ({hexdump})", flush=True)


def read_frame(ser: serial.Serial) -> bytes | None:
    """Reads bytes up to and including CR (0x0D). Returns bytes without the CR,
    or None on timeout with nothing received."""
    buf = bytearray()
    deadline = time.time() + 5.0
    while time.time() < deadline:
        byte = ser.read(1)
        if not byte:
            if buf:
                continue
            return None
        if byte == b"\r":
            return bytes(buf)
        buf += byte
    return None


def handle_request(ser: serial.Serial, state: InverterState, fault: str, raw: bytes) -> None:
    log("RX", raw + b"\r")

    if fault == "garbage":
        junk = bytes([0xFF, 0x00, 0xAB]) + b"\r"
        log("TX (garbage fault)", junk)
        ser.write(junk)
        return

    if fault == "timeout":
        log("TX", b"<suppressed - timeout fault>")
        return

    cmd_bytes = strip_crc(raw)
    cmd = cmd_bytes.decode("ascii", errors="replace")
    payload = build_response(state, cmd)
    frame = build_frame(payload)

    if fault == "bad-crc":
        frame = frame[:-3] + bytes([0x00, 0x00]) + frame[-1:]

    log("TX", frame)
    ser.write(frame)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="COM port, e.g. COM5")
    parser.add_argument("--scenario", default="normal", choices=SCENARIO_NAMES)
    parser.add_argument("--fault", default="none", choices=FAULT_MODES,
                         help="Inject a fault on every response for robustness testing")
    args = parser.parse_args()

    state = scenario(args.scenario)
    print(f"Inverter emulator — port={args.port} baud={BAUD} scenario={args.scenario} fault={args.fault}")
    print("Ctrl+C to stop.\n")

    with serial.Serial(args.port, BAUD, bytesize=8, parity="N", stopbits=1, timeout=0.2) as ser:
        try:
            while True:
                raw = read_frame(ser)
                if raw is None:
                    continue
                if len(raw) < 2:
                    continue
                handle_request(ser, state, args.fault, raw)
        except KeyboardInterrupt:
            print("\nStopped.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
