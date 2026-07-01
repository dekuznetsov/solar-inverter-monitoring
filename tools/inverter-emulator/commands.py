"""Command dispatch: builds Voltronic response payloads from InverterState.

Response payloads returned here do NOT include the CRC/CR framing —
that's added by protocol.build_frame() in main.py.
"""

from __future__ import annotations

import re

from state import InverterState


def qpigs(s: InverterState) -> bytes:
    fields = [
        f"{s.grid_voltage:.1f}",
        f"{s.grid_frequency:.1f}",
        f"{s.output_voltage:.1f}",
        f"{s.output_frequency:.1f}",
        f"{s.output_apparent_power:04d}",
        f"{s.output_active_power:04d}",
        f"{s.output_load_percent:03d}",
        f"{s.bus_voltage:03.0f}",
        f"{s.battery_voltage:05.2f}",
        f"{s.battery_charge_current:03d}",
        f"{s.battery_capacity:03d}",
        f"{s.heatsink_temperature:04d}",
        f"{s.pv_input_current:04.1f}",
        f"{s.pv_input_voltage:.1f}",
        f"{s.battery_scc_voltage:05.2f}",
        f"{s.battery_discharge_current:05d}",
        s.status_flags,
        "00",
        "00",
        f"{s.pv_input_power:05d}",
    ]
    return b"(" + " ".join(fields).encode("ascii")


def qpiri(s: InverterState) -> bytes:
    fields = [
        f"{s.grid_rating_voltage:.1f}",
        f"{s.grid_rating_current:.1f}",
        f"{s.output_rating_voltage:.1f}",
        f"{s.output_rating_frequency:.1f}",
        f"{s.output_rating_current:.1f}",
        f"{s.output_rating_apparent_power:04d}",
        f"{s.output_rating_active_power:04d}",
        f"{s.battery_rating_voltage:.1f}",
        f"{s.battery_recharge_voltage:.1f}",
        f"{s.battery_under_voltage:.1f}",
        f"{s.battery_bulk_voltage:.1f}",
        f"{s.battery_float_voltage:.1f}",
        f"{s.battery_type:d}",
        f"{s.max_ac_charge_current:03d}",
        f"{s.max_charge_current:03d}",
        f"{s.input_voltage_range:d}",
        f"{s.output_source_priority:d}",
        f"{s.charger_source_priority:d}",
        f"{s.parallel_max_num:d}",
        f"{s.machine_type:02d}",
        f"{s.topology:d}",
        f"{s.output_mode:d}",
    ]
    return b"(" + " ".join(fields).encode("ascii")


def qpiws(s: InverterState) -> bytes:
    return b"(" + s.warning_bits.encode("ascii")


def qmod(s: InverterState) -> bytes:
    return b"(" + s.mode.encode("ascii")


_SET_PRIORITY = re.compile(r"^POP0(\d)$")
_SET_CHARGER_PRIORITY = re.compile(r"^PCP0(\d)$")
_SET_MAX_CHARGE = re.compile(r"^MNCHGC0(\d{2})$")
_SET_MAX_AC_CHARGE = re.compile(r"^MUCHGC0(\d{2})$")
_SET_BULK_V = re.compile(r"^PCVV(\d{2}\.\d)$")
_SET_FLOAT_V = re.compile(r"^PBFT(\d{2}\.\d)$")
_SET_RECHARGE_V = re.compile(r"^PBCV(\d{2}\.\d)$")
_SET_DISCHARGE_V = re.compile(r"^PSDV(\d{2}\.\d)$")


def handle_control(s: InverterState, cmd: str) -> bool:
    """Mutate state for a recognized control command. Returns True if ACKed."""
    m = _SET_PRIORITY.match(cmd)
    if m:
        s.output_source_priority = int(m.group(1))
        return True

    m = _SET_CHARGER_PRIORITY.match(cmd)
    if m:
        s.charger_source_priority = int(m.group(1))
        return True

    m = _SET_MAX_CHARGE.match(cmd)
    if m:
        s.max_charge_current = int(m.group(1))
        return True

    m = _SET_MAX_AC_CHARGE.match(cmd)
    if m:
        s.max_ac_charge_current = int(m.group(1))
        return True

    m = _SET_BULK_V.match(cmd)
    if m:
        s.battery_bulk_voltage = float(m.group(1))
        return True

    m = _SET_FLOAT_V.match(cmd)
    if m:
        s.battery_float_voltage = float(m.group(1))
        return True

    m = _SET_RECHARGE_V.match(cmd)
    if m:
        s.battery_recharge_voltage = float(m.group(1))
        return True

    m = _SET_DISCHARGE_V.match(cmd)
    if m:
        return True  # accepted but not modeled in state

    return False


_READ_HANDLERS = {
    "QPIGS": qpigs,
    "QPIRI": qpiri,
    "QPIWS": qpiws,
    "QMOD": qmod,
}


def build_response(s: InverterState, cmd: str) -> bytes:
    """Returns the response payload (without CRC/CR), or None if unrecognized."""
    handler = _READ_HANDLERS.get(cmd)
    if handler:
        return handler(s)

    if handle_control(s, cmd):
        return b"(ACK"

    return b"(NAK"
