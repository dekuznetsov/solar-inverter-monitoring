from protocol import build_frame, calc_crc, crc_bytes
from state import InverterState
from main import read_frame, handle_request


class FakeSerial:
    def __init__(self, incoming: bytes):
        self._incoming = bytearray(incoming)
        self.written = bytearray()

    def read(self, n: int) -> bytes:
        if not self._incoming:
            return b""
        chunk = bytes(self._incoming[:n])
        del self._incoming[:n]
        return chunk

    def write(self, data: bytes) -> None:
        self.written += data


def request_frame(cmd: str) -> bytes:
    """Builds a command frame the way the ESP32 firmware sends it:
    cmd + crc_hi + crc_lo (no leading '(' for requests)."""
    crc = calc_crc(cmd.encode("ascii"))
    return cmd.encode("ascii") + crc_bytes(crc) + b"\r"


def test_read_frame_strips_cr():
    ser = FakeSerial(request_frame("QMOD"))
    frame = read_frame(ser)
    assert frame == request_frame("QMOD")[:-1]


def test_read_frame_timeout_returns_none():
    ser = FakeSerial(b"")
    assert read_frame(ser) is None


def test_handle_request_qmod_responds():
    ser = FakeSerial(b"")
    state = InverterState()
    raw = request_frame("QMOD")[:-1]
    handle_request(ser, state, "none", raw)
    assert ser.written == build_frame(b"(L")


def test_handle_request_timeout_fault_suppresses_response():
    ser = FakeSerial(b"")
    state = InverterState()
    raw = request_frame("QMOD")[:-1]
    handle_request(ser, state, "timeout", raw)
    assert ser.written == b""


def test_handle_request_garbage_fault_sends_junk():
    ser = FakeSerial(b"")
    state = InverterState()
    raw = request_frame("QMOD")[:-1]
    handle_request(ser, state, "garbage", raw)
    assert ser.written == bytes([0xFF, 0x00, 0xAB]) + b"\r"


def test_handle_request_bad_crc_fault_corrupts_response():
    ser = FakeSerial(b"")
    state = InverterState()
    raw = request_frame("QMOD")[:-1]
    handle_request(ser, state, "bad-crc", raw)
    good = build_frame(b"(L")
    assert ser.written != good
    assert ser.written[:-3] == good[:-3]  # payload unchanged, only CRC corrupted
