from commands import qpigs, qpiri, qpiws, qmod, build_response
from state import InverterState, scenario

# Must match the fixtures in firmware/test/test_native/test_protocol.cpp exactly —
# same default values, same field widths.
QPIGS_RESPONSE = (
    "230.0 50.0 230.0 50.0 0690 0530 018 376 54.00 013 094 0035 "
    "01.2 327.0 00.00 00000 00110110 00 00 00394"
)
QPIRI_RESPONSE = (
    "230.0 21.7 230.0 50.0 21.7 6200 5200 48.0 46.0 42.0 57.6 54.0 2 050 060 1 2 1 9 01 1 0"
)


def test_qpigs_matches_firmware_fixture():
    assert qpigs(InverterState()) == b"(" + QPIGS_RESPONSE.encode()


def test_qpiri_matches_firmware_fixture():
    assert qpiri(InverterState()) == b"(" + QPIRI_RESPONSE.encode()


def test_qpiws_all_clear():
    assert qpiws(InverterState()) == b"(" + b"0" * 37


def test_qmod_default_is_line():
    assert qmod(InverterState()) == b"(L"


def test_grid_loss_scenario_reports_no_grid():
    s = scenario("grid-loss")
    resp = qpigs(s).decode()
    assert resp.startswith("(0.0 0.0")
    assert s.mode == "B"


def test_set_output_priority_acks_and_mutates():
    s = InverterState()
    assert build_response(s, "POP02") == b"(ACK"
    assert s.output_source_priority == 2


def test_set_max_charge_current_acks_and_mutates():
    s = InverterState()
    assert build_response(s, "MNCHGC045") == b"(ACK"
    assert s.max_charge_current == 45


def test_set_bulk_voltage_acks_and_mutates():
    s = InverterState()
    assert build_response(s, "PCVV58.4") == b"(ACK"
    assert s.battery_bulk_voltage == 58.4


def test_unrecognized_command_naks():
    s = InverterState()
    assert build_response(s, "GARBAGE") == b"(NAK"
