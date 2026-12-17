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
    "initial_velocity_fps": (11, "double"),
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


def encode_float(value: float) -> bytes:
    """Encode a float using ByteReader mode 0 (raw IEEE-754 float)."""
    return struct.pack("<Bf", 0, value)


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
        "initial_velocity_fps": 2800.0,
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
                "initial_velocity_fps": 2650.0,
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
                "initial_velocity_fps": 2750.0,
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


G7_KNOTS = (
    0.000000000,
    0.555277646,
    0.597798944,
    0.760380208,
    0.885442734,
    0.940470278,
    1.003001571,
    1.018009067,
    1.075537801,
    1.213106632,
    1.373186588,
    1.688344240,
    2.126063108,
    2.808904648,
    3.926963568,
    5.000000000,
)

G7_SAMPLE_POINTS = (
    (0.00, 0.11980),
    (0.25, 0.11940),
    (0.50, 0.11940),
    (0.75, 0.12150),
    (0.85, 0.13060),
    (0.95, 0.20540),
    (1.00, 0.38030),
    (1.05, 0.40430),
    (1.10, 0.40140),
    (1.25, 0.38100),
    (1.50, 0.34400),
    (2.00, 0.29800),
    (2.50, 0.26970),
    (3.00, 0.24240),
    (4.00, 0.19350),
    (5.00, 0.16180),
)


def _fritsch_carlson_coefs(
    points: tuple[tuple[float, float], ...], knots: tuple[float, ...], scale: float
) -> list[float]:
    """Compute 60 Hermite spline coefficients matching source/splines.hpp."""
    xs = [p[0] for p in points]
    ys = [p[1] * scale for p in points]
    n = len(xs)

    def secant(i: int) -> float:
        return (ys[i + 1] - ys[i]) / (xs[i + 1] - xs[i])

    def tangent(i: int) -> float:
        if n == 2 or i == 0:
            return secant(0)
        if i == n - 1:
            return secant(n - 2)
        d_prev = secant(i - 1)
        d_next = secant(i)
        if d_prev * d_next <= 0.0:
            return 0.0
        h_prev = xs[i] - xs[i - 1]
        h_next = xs[i + 1] - xs[i]
        w1 = 2.0 * h_next + h_prev
        w2 = h_next + 2.0 * h_prev
        return (w1 + w2) / (w1 / d_prev + w2 / d_next)

    def hermite(x0: float, x1: float, y0: float, y1: float, m0: float, m1: float):
        h = x1 - x0
        d = (y1 - y0) / h
        return (
            y0,
            m0,
            (3.0 * d - 2.0 * m0 - m1) / h,
            (m0 + m1 - 2.0 * d) / (h * h),
        )

    def eval_with_deriv(v: float) -> tuple[float, float]:
        idx = 0
        for i in range(n - 1):
            if xs[i] <= v:
                idx = i
        c = hermite(xs[idx], xs[idx + 1], ys[idx], ys[idx + 1], tangent(idx), tangent(idx + 1))
        t = v - xs[idx]
        val = c[0] + t * (c[1] + t * (c[2] + t * c[3]))
        deriv = c[1] + t * (2.0 * c[2] + 3.0 * c[3] * t)
        return val, deriv

    coefs: list[float] = []
    p_val, p_deriv = eval_with_deriv(knots[0])
    for i in range(len(knots) - 1):
        q_val, q_deriv = eval_with_deriv(knots[i + 1])
        coefs.extend(hermite(knots[i], knots[i + 1], p_val, q_val, p_deriv, q_deriv))
        p_val, p_deriv = q_val, q_deriv
    return coefs


def encode_float_pairs(pairs: list[tuple[float, float]]) -> bytes:
    """Encode count (u8) followed by (x, y) float pairs."""
    out = bytearray(encode_u8(len(pairs)))
    for x_val, y_val in pairs:
        out.extend(encode_float(x_val))
        out.extend(encode_float(y_val))
    return bytes(out)


def encode_wind_points(points: list[tuple[float, float, float, float]]) -> bytes:
    """Encode count (u8) followed by {range_ft, heading_deg, speed_mph, height_ft}."""
    out = bytearray(encode_u8(len(points)))
    for range_ft, heading_deg, speed_mph, height_ft in points:
        out.extend(encode_double(range_ft))
        out.extend(encode_double(heading_deg))
        out.extend(encode_double(speed_mph))
        out.extend(encode_double(height_ft))
    return bytes(out)


def generate_builder_tables_seeds(out_dir: Path) -> None:
    """Write deterministic builder_tables corpus seeds."""
    out_dir.mkdir(parents=True, exist_ok=True)

    custom_table = [(m, cd * 4.0) for m, cd in G7_SAMPLE_POINTS]
    bc_bands = [(1500.0, 0.240), (2200.0, 0.255), (2800.0, 0.270)]
    native_coefs = _fritsch_carlson_coefs(G7_SAMPLE_POINTS, G7_KNOTS, 4.0)
    wind_profile = [
        (0.0, 90.0, 10.0, 6.0),
        (1500.0, 85.0, 14.0, 10.0),
        (3000.0, 95.0, 18.0, 15.0),
    ]

    seed_custom_table_valid = (
        struct.pack("<BBB", 0x00, 0x01, 0x00)
        + encode_float_pairs(custom_table)
    )
    seed_bc_bands_valid = (
        struct.pack("<BBB", 0x01, 0x02, 0x00)
        + encode_u8(7)
        + encode_float_pairs(bc_bands)
    )
    seed_native_coefs_valid = (
        struct.pack("<BBB", 0x00, 0x03, 0x00)
        + b"".join(encode_float(c) for c in native_coefs)
    )
    seed_wind_profile_valid = (
        struct.pack("<BBB", 0x04, 0x10, 0x00)
        + encode_double(0.143)
        + encode_wind_points(wind_profile)
    )
    seed_override_and_copy = (
        struct.pack("<BBB", 0x05, 0x19, 0x07)
        + encode_u8(7)
        + encode_double(0.143)
        + encode_float_pairs(custom_table)
        + encode_float_pairs(bc_bands)
        + encode_wind_points(wind_profile)
    )
    seed_null_pointers = (
        struct.pack("<BBB", 0x00, 0xF9, 0x08)
        + encode_u8(3)
        + encode_u8(3)
        + encode_u8(3)
    )

    seeds = {
        "seed_empty": b"",
        "seed_one_byte": b"\x00",
        "seed_custom_table_valid": seed_custom_table_valid,
        "seed_bc_bands_valid": seed_bc_bands_valid,
        "seed_native_coefs_valid": seed_native_coefs_valid,
        "seed_wind_profile_valid": seed_wind_profile_valid,
        "seed_override_and_copy": seed_override_and_copy,
        "seed_null_pointers": seed_null_pointers,
    }

    for filename, data in seeds.items():
        (out_dir / filename).write_bytes(data)


def main() -> None:
    """Generate all fuzz seed corpora."""
    fuzz_dir = Path(__file__).resolve().parent
    generate_builder_config_seeds(fuzz_dir / "corpus" / "builder_config")
    generate_builder_tables_seeds(fuzz_dir / "corpus" / "builder_tables")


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
