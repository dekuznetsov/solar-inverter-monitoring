"""Simulated inverter state, mirroring voltronic::StatusData/RatingData/WarningData."""

from __future__ import annotations

from dataclasses import dataclass, replace


@dataclass
class InverterState:
    mode: str = "L"  # P/S/L/B/F/H — see voltronic::modeChar

    grid_voltage: float = 230.0
    grid_frequency: float = 50.0
    output_voltage: float = 230.0
    output_frequency: float = 50.0
    output_apparent_power: int = 690
    output_active_power: int = 530
    output_load_percent: int = 18
    bus_voltage: float = 376.0
    battery_voltage: float = 54.0
    battery_charge_current: int = 13
    battery_capacity: int = 94
    heatsink_temperature: int = 35
    pv_input_current: float = 1.2
    pv_input_voltage: float = 327.0
    battery_scc_voltage: float = 0.0
    battery_discharge_current: int = 0
    status_flags: str = "00110110"
    pv_input_power: int = 394

    # QPIRI ratings
    grid_rating_voltage: float = 230.0
    grid_rating_current: float = 21.7
    output_rating_voltage: float = 230.0
    output_rating_frequency: float = 50.0
    output_rating_current: float = 21.7
    output_rating_apparent_power: int = 6200
    output_rating_active_power: int = 5200
    battery_rating_voltage: float = 48.0
    battery_recharge_voltage: float = 46.0
    battery_under_voltage: float = 42.0
    battery_bulk_voltage: float = 57.6
    battery_float_voltage: float = 54.0
    battery_type: int = 2
    max_ac_charge_current: int = 50
    max_charge_current: int = 60
    input_voltage_range: int = 1
    output_source_priority: int = 2
    charger_source_priority: int = 1
    parallel_max_num: int = 9
    machine_type: int = 1
    topology: int = 1
    output_mode: int = 0

    # QPIWS warnings — all bits default clear
    warning_bits: str = "0" * 37


def scenario(name: str) -> InverterState:
    base = InverterState()
    if name == "normal":
        return base
    if name == "grid-loss":
        return replace(
            base,
            mode="B",
            grid_voltage=0.0,
            grid_frequency=0.0,
            battery_discharge_current=15,
            battery_charge_current=0,
        )
    if name == "battery-low":
        w = list(base.warning_bits)
        w[10] = "1"  # batteryLowAlarm
        return replace(
            base,
            battery_voltage=44.0,
            battery_capacity=15,
            battery_discharge_current=12,
            battery_charge_current=0,
            warning_bits="".join(w),
        )
    if name == "overload":
        w = list(base.warning_bits)
        w[15] = "1"  # overload
        return replace(
            base,
            output_load_percent=112,
            output_active_power=6800,
            output_apparent_power=7200,
            warning_bits="".join(w),
        )
    if name == "pv-charging":
        return replace(
            base,
            mode="L",
            pv_input_voltage=340.0,
            pv_input_current=8.5,
            pv_input_power=2890,
            battery_charge_current=45,
            battery_capacity=78,
        )
    raise ValueError(f"unknown scenario: {name}")


SCENARIO_NAMES = ["normal", "grid-loss", "battery-low", "overload", "pv-charging"]
