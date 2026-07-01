from protocol import calc_crc, crc_bytes, build_frame, strip_crc


def test_crc_known_qpigs():
    assert calc_crc(b"QPIGS") == 0xB7A9


def test_crc_known_qpiri():
    assert calc_crc(b"QPIRI") == 0xF854


def test_crc_known_qmod():
    assert calc_crc(b"QMOD") == 0x49C1


def test_crc_empty():
    assert calc_crc(b"") == 0x0000


def test_crc_single_byte():
    assert calc_crc(b"A") != 0


def test_build_frame_roundtrip():
    frame = build_frame(b"(ACK")
    assert frame.endswith(b"\r")
    payload = strip_crc(frame[:-1])
    assert payload == b"(ACK"


def test_reserved_byte_adjustment():
    # CRC bytes must never be 0x0a, 0x0d, or 0x28 (reserved in the protocol)
    for cmd in [b"QPIGS", b"QPIRI", b"QPIWS", b"QMOD", b"POP00", b"PCP01"]:
        crc = calc_crc(cmd)
        hi, lo = crc_bytes(crc)
        assert hi not in (0x0A, 0x0D, 0x28)
        assert lo not in (0x0A, 0x0D, 0x28)


def test_strip_crc_short_input():
    assert strip_crc(b"") == b""
    assert strip_crc(b"A") == b""
