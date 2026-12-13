#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Generate deterministic seed corpus files for lob libFuzzer targets."""

from pathlib import Path
import struct

# Scalar setter bit indices matching fuzz_builder_config.cpp (bits 0..36).
SETTER_SPECS = {
    "bc": (0, "double"),
    "bc_atmosphere": (1, "u8"),
    "bc_drag_function": (2, "u8"),
    "diameter_in": (3, "double"),
    "meplat_diameter_in": (4, "double"),
    "base_diameter_in": (5, "double"),
    "length_in": (6, "double"),
    "nose_length_in": (7, "double"),
    "tail_length_in": (8, "double"),
    "ogive_rtr": (9, "double"),
    "mass_grains": (10, "double"),
    "initial_velocity_fps": (11, "u16"),
    "optic_height_in": (12, "double"),
    "optic_lateral_offset_in": (13, "double"),
    "twist_in_per_turn": (14, "double"),
    "zero_angle_moa": (15, "double"),
    "zero_azimuth_moa": (16, "double"),
    "zero_distance_yds": (17, "double"),
    "zero_impact_height_in": (18, "double"),
    "altitude_firing_site_ft": (19, "double"),
    "air_pressure_inhg": (20, "double"),
    "altitude_barometer_ft": (21, "double"),
    "temperature_deg_f": (22, "double"),
    "altitude_thermometer_ft": (23, "double"),
    "relative_humidity_pct": (24, "double"),
    "wind_heading_clock": (25, "u8"),
    "wind_heading_deg": (26, "double"),
    "wind_speed_fps": (27, "double"),
    "wind_speed_mph": (28, "double"),
    "wind_shear_exponent": (29, "double"),
    "azimuth_deg": (30, "double"),
    "latitude_deg": (31, "double"),
    "range_angle_deg": (32, "double"),
    "minimum_speed": (33, "u16"),
    "minimum_energy": (34, "u16"),
    "maximum_time": (35, "double"),
    "step_size": (36, "u16"),
}


def encode_double(value: float) -> bytes:
    """Encode a double using ByteReader mode 0 (raw IEEE-754 double)."""
    return struct.pack("<Bd", 0, value)


def encode_u16(value: int) -> bytes:
    """Encode a uint16_t for ByteReader::ReadU16."""
    return struct.pack("<H", value)


def encode_u8(value: int) -> bytes:
    """Encode a uint8_t for ByteReader::ReadU8."""
    return struct.pack("<B", value)


def build_builder_config_seed(mode: int, values: dict) -> bytes:
    """Pack a seed matching fuzz_builder_config.cpp's byte layout."""
    mask = 0
    indexed_entries = []
    for name, val in values.items():
        bit, kind = SETTER_SPECS[name]
        mask |= 1 << bit
        indexed_entries.append((bit, kind, val))
    indexed_entries.sort(key=lambda item: item[0])

    payload = bytearray(struct.pack("<BQ", mode, mask))
    for _, kind, val in indexed_entries:
        if kind == "double":
            payload.extend(encode_double(val))
        elif kind == "u16":
            payload.extend(encode_u16(val))
        elif kind == "u8":
            payload.extend(encode_u8(val))
        else:
            raise ValueError(f"Unknown kind: {kind}")
    return bytes(payload)


def generate_builder_config_seeds(out_dir: Path) -> None:
    """Write deterministic builder_config corpus seeds."""
    out_dir.mkdir(parents=True, exist_ok=True)

    minimal_g1 = {
        "bc": 0.45,
        "bc_drag_function": 1,
        "initial_velocity_fps": 2800,
        "zero_distance_yds": 100.0,
    }

    seeds = {
        "seed_empty": b"",
        "seed_one_byte": b"\x00",
        "seed_minimal_g1": build_builder_config_seed(0x00, minimal_g1),
        "seed_g7_elr_coriolis": build_builder_config_seed(
            0x00,
            {
                "bc": 0.275,
                "bc_atmosphere": 1,
                "bc_drag_function": 7,
                "diameter_in": 0.308,
                "length_in": 1.38,
                "mass_grains": 175.0,
                "initial_velocity_fps": 2650,
                "optic_height_in": 2.0,
                "optic_lateral_offset_in": 0.5,
                "twist_in_per_turn": 10.0,
                "zero_distance_yds": 100.0,
                "altitude_firing_site_ft": 5000.0,
                "air_pressure_inhg": 24.9,
                "temperature_deg_f": 45.0,
                "relative_humidity_pct": 35.0,
                "azimuth_deg": 90.0,
                "latitude_deg": 45.0,
            },
        ),
        "seed_boatright_full": build_builder_config_seed(
            0x00,
            {
                "bc": 0.31,
                "bc_drag_function": 7,
                "diameter_in": 0.338,
                "meplat_diameter_in": 0.06,
                "base_diameter_in": 0.28,
                "length_in": 1.65,
                "nose_length_in": 0.85,
                "tail_length_in": 0.25,
                "ogive_rtr": 0.75,
                "mass_grains": 300.0,
                "initial_velocity_fps": 2750,
                "optic_height_in": 2.2,
                "twist_in_per_turn": 9.5,
                "zero_distance_yds": 200.0,
                "wind_heading_deg": 90.0,
                "wind_speed_mph": 12.0,
                "wind_shear_exponent": 0.143,
                "range_angle_deg": 15.0,
            },
        ),
        "seed_lifecycle_copy_reset_null": build_builder_config_seed(
            0x0F, minimal_g1
        ),
    }

    for filename, data in seeds.items():
        (out_dir / filename).write_bytes(data)


def main() -> None:
    """Generate all fuzz seed corpora."""
    fuzz_dir = Path(__file__).resolve().parent
    generate_builder_config_seeds(fuzz_dir / "corpus" / "builder_config")


if __name__ == "__main__":
    main()

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
