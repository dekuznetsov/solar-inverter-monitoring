"""Voltronic/Axpert protocol framing — CRC16-CCITT and frame build/parse.

Mirrors the algorithm in firmware/include/voltronic_protocol.h so all three
implementations (C++, JS, Python) are verified against the same known CRC
values in their respective test suites.
"""

from __future__ import annotations

RESERVED_BYTES = (0x28, 0x0D, 0x0A)


def calc_crc(data: bytes) -> int:
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def _adjust_reserved(b: int) -> int:
    return b + 1 if b in RESERVED_BYTES else b


def crc_bytes(crc: int) -> bytes:
    hi = _adjust_reserved((crc >> 8) & 0xFF)
    lo = _adjust_reserved(crc & 0xFF)
    return bytes([hi, lo])


def build_frame(payload: bytes) -> bytes:
    """payload should already include a leading '(' for data/ACK/NAK responses."""
    crc = calc_crc(payload)
    return payload + crc_bytes(crc) + b"\r"


def strip_crc(frame_without_cr: bytes) -> bytes:
    """Given a received frame with the CR already removed, drop the trailing
    2 CRC bytes and return the command/payload text as bytes."""
    if len(frame_without_cr) < 2:
        return b""
    return frame_without_cr[:-2]
