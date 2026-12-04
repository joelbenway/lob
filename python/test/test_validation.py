#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Validation tests for ``lob_ballistics`` scalar inputs and conversions."""

from __future__ import annotations

import array
from dataclasses import FrozenInstanceError
import math
import unittest


class ScalarValidationTest(unittest.TestCase):
    def test_finite_float_accepts_ints_and_floats(self) -> None:
        from lob_ballistics._convert import finite_float

        self.assertEqual(finite_float(0, "x"), 0.0)
        self.assertIsInstance(finite_float(0, "x"), float)
        self.assertEqual(finite_float(-42, "x"), -42.0)
        self.assertEqual(finite_float(3.5, "x"), 3.5)

    def test_finite_float_rejects_invalid_types(self) -> None:
        from lob_ballistics._convert import finite_float

        for bad in ("100", None, True, False, {}, [1.0], 1 + 2j):
            with self.subTest(value=bad):
                with self.assertRaises(TypeError):
                    finite_float(bad, "value")

    def test_finite_float_rejects_non_finite_values(self) -> None:
        from lob_ballistics._convert import finite_float

        for bad in (math.nan, math.inf, -math.inf):
            with self.subTest(value=bad):
                with self.assertRaises(ValueError):
                    finite_float(bad, "value")

    def test_unary_conversion_validation(self) -> None:
        from lob_ballistics._convert import yd_to_ft

        for bad in ("100", None, True, False, {}):
            with self.subTest(value=bad):
                with self.assertRaises(TypeError):
                    yd_to_ft(bad)  # type: ignore[arg-type]

        for bad in (math.nan, math.inf, -math.inf):
            with self.subTest(value=bad):
                with self.assertRaises(ValueError):
                    yd_to_ft(bad)

    def test_binary_conversion_validation(self) -> None:
        from lob_ballistics._convert import moa_to_inch

        for bad in ("100", None, True, False, {}):
            with self.subTest(arg="value", value=bad):
                with self.assertRaises(TypeError):
                    moa_to_inch(bad, 100.0)  # type: ignore[arg-type]
            with self.subTest(arg="range_ft", value=bad):
                with self.assertRaises(TypeError):
                    moa_to_inch(1.0, bad)  # type: ignore[arg-type]

        for bad in (math.nan, math.inf, -math.inf):
            with self.subTest(arg="value", value=bad):
                with self.assertRaises(ValueError):
                    moa_to_inch(bad, 100.0)
            with self.subTest(arg="range_ft", value=bad):
                with self.assertRaises(ValueError):
                    moa_to_inch(1.0, bad)


class DataclassAndVersionTest(unittest.TestCase):
    def test_forward_row_frozen_and_slotted(self) -> None:
        from lob_ballistics._api import ForwardRow

        row = ForwardRow(
            range_ft=300,
            range_yds=100.0,
            velocity_fps=2500,
            energy_ft_lbs=1942,
            elevation_inch=-1.5,
            deflection_inch=0.75,
            time_of_flight_sec=0.115,
        )
        self.assertEqual(row.range_ft, 300)
        self.assertEqual(row.range_yds, 100.0)
        self.assertEqual(row.velocity_fps, 2500)
        self.assertEqual(row.energy_ft_lbs, 1942)
        self.assertEqual(row.elevation_inch, -1.5)
        self.assertEqual(row.deflection_inch, 0.75)
        self.assertEqual(row.time_of_flight_sec, 0.115)
        self.assertFalse(hasattr(row, "__dict__"))
        with self.assertRaises(FrozenInstanceError):
            row.range_ft = 600  # type: ignore[misc]

    def test_inverse_row_frozen_and_slotted(self) -> None:
        from lob_ballistics._api import InverseRow

        row = InverseRow(
            range_ft=1500,
            range_yds=500.0,
            velocity_fps=1900,
            energy_ft_lbs=1120,
            elevation_moa=10.25,
            deflection_moa=2.5,
            time_of_flight_sec=0.68,
        )
        self.assertEqual(row.range_ft, 1500)
        self.assertEqual(row.range_yds, 500.0)
        self.assertEqual(row.velocity_fps, 1900)
        self.assertEqual(row.energy_ft_lbs, 1120)
        self.assertEqual(row.elevation_moa, 10.25)
        self.assertEqual(row.deflection_moa, 2.5)
        self.assertEqual(row.time_of_flight_sec, 0.68)
        self.assertFalse(hasattr(row, "__dict__"))
        with self.assertRaises(FrozenInstanceError):
            row.elevation_moa = 11.0  # type: ignore[misc]

    def test_wind_point_frozen_slotted_and_default(self) -> None:
        from lob_ballistics._api import WindPoint

        pt = WindPoint(range_ft=0.0, heading_deg=90.0, speed_mph=10.0)
        self.assertEqual(pt.range_ft, 0.0)
        self.assertEqual(pt.heading_deg, 90.0)
        self.assertEqual(pt.speed_mph, 10.0)
        self.assertIsNone(pt.height_ft)
        self.assertFalse(hasattr(pt, "__dict__"))

        pt_with_h = WindPoint(
            range_ft=500.0, heading_deg=270.0, speed_mph=5.0, height_ft=15.0
        )
        self.assertEqual(pt_with_h.height_ft, 15.0)
        with self.assertRaises(FrozenInstanceError):
            pt.speed_mph = 12.0  # type: ignore[misc]

    def test_version_returns_library_version_string(self) -> None:
        from lob_ballistics import _ffi
        from lob_ballistics._api import version

        v = version()
        self.assertIsInstance(v, str)
        self.assertEqual(v, _ffi.lib.LobVersion().decode("utf-8"))
        self.assertRegex(v, r"^\d+\.\d+\.\d+")


class ApiValidatorTest(unittest.TestCase):
    def test_strict_int(self) -> None:
        from lob_ballistics._api import DragFunction, _strict_int

        self.assertEqual(_strict_int(0, "n"), 0)
        self.assertEqual(_strict_int(-5, "n"), -5)
        self.assertEqual(_strict_int(DragFunction.G7, "n"), 7)
        for bad in (True, False, 1.0, 1.5, "1", None, 1 + 0j):
            with self.subTest(value=bad):
                with self.assertRaises(TypeError):
                    _strict_int(bad, "n")

    def test_uint16(self) -> None:
        from lob_ballistics._api import _uint16

        self.assertEqual(_uint16(0, "n"), 0)
        self.assertEqual(_uint16(2800, "n"), 2800)
        self.assertEqual(_uint16(0xFFFF, "n"), 0xFFFF)
        for bad in (True, False, 100.0, "100", None):
            with self.subTest(type_bad=bad):
                with self.assertRaises(TypeError):
                    _uint16(bad, "n")
        for bad in (-1, 0x10000):
            with self.subTest(range_bad=bad):
                with self.assertRaises(ValueError):
                    _uint16(bad, "n")

    def test_clock_angle(self) -> None:
        from lob_ballistics._api import _clock_angle

        for hour in range(1, 13):
            self.assertEqual(_clock_angle(hour, "clock"), hour)
        for bad in (True, False, 3.0, "3", None):
            with self.subTest(type_bad=bad):
                with self.assertRaises(TypeError):
                    _clock_angle(bad, "clock")
        for bad in (0, -1, 13):
            with self.subTest(range_bad=bad):
                with self.assertRaises(ValueError):
                    _clock_angle(bad, "clock")

    def test_enum_value(self) -> None:
        from lob_ballistics._api import (
            Atmosphere,
            DragFunction,
            _enum_value,
        )

        atmo_aliases = {
            "ArmyStandardMetro": int(Atmosphere.ARMY_STANDARD_METRO),
            "ARMY_STANDARD_METRO": int(Atmosphere.ARMY_STANDARD_METRO),
            "ICAO": int(Atmosphere.ICAO),
        }
        drag_aliases: dict[str, int] = {}

        self.assertEqual(_enum_value(DragFunction.G7, DragFunction, drag_aliases, "df"), 7)
        self.assertEqual(_enum_value(1, DragFunction, drag_aliases, "df"), 1)
        self.assertEqual(_enum_value("G1", DragFunction, drag_aliases, "df"), 1)
        self.assertEqual(_enum_value("G8", DragFunction, drag_aliases, "df"), 8)

        self.assertEqual(_enum_value(Atmosphere.ICAO, Atmosphere, atmo_aliases, "atmo"), 1)
        self.assertEqual(_enum_value(0, Atmosphere, atmo_aliases, "atmo"), 0)
        self.assertEqual(_enum_value("ArmyStandardMetro", Atmosphere, atmo_aliases, "atmo"), 0)
        self.assertEqual(_enum_value("ARMY_STANDARD_METRO", Atmosphere, atmo_aliases, "atmo"), 0)
        self.assertEqual(_enum_value("ICAO", Atmosphere, atmo_aliases, "atmo"), 1)

        for bad in (True, False, 1.0, None, [], {}):
            with self.subTest(type_bad=bad):
                with self.assertRaises(TypeError):
                    _enum_value(bad, DragFunction, drag_aliases, "df")
                with self.assertRaises(TypeError):
                    _enum_value(bad, Atmosphere, atmo_aliases, "atmo")

        for bad in ("G3", "g1", "", 0, 3, 99):
            with self.subTest(drag_val_bad=bad):
                with self.assertRaises(ValueError):
                    _enum_value(bad, DragFunction, drag_aliases, "df")

        for bad in ("icao", "Standard", "", -1, 2):
            with self.subTest(atmo_val_bad=bad):
                with self.assertRaises(ValueError):
                    _enum_value(bad, Atmosphere, atmo_aliases, "atmo")

    def test_float_sequence(self) -> None:
        from lob_ballistics._api import _float_sequence

        self.assertEqual(_float_sequence([1, 2.5, -3], "vals"), [1.0, 2.5, -3.0])
        self.assertEqual(_float_sequence((x for x in (4, 5)), "vals"), [4.0, 5.0])
        self.assertEqual(
            _float_sequence(array.array("d", [1.5, 2.5]), "vals"), [1.5, 2.5]
        )
        self.assertEqual(_float_sequence([], "vals"), [])

        for bad_seq in ("123", b"123", bytearray(b"123"), {"a": 1}, None, 42):
            with self.subTest(bad_seq=bad_seq):
                with self.assertRaises(TypeError):
                    _float_sequence(bad_seq, "vals")

        for bad_elem in (True, False, "1.0", None):
            with self.subTest(bad_elem_type=bad_elem):
                with self.assertRaises(TypeError):
                    _float_sequence([1.0, bad_elem], "vals")

        for bad_elem in (math.nan, math.inf, -math.inf):
            with self.subTest(bad_elem_val=bad_elem):
                with self.assertRaises(ValueError):
                    _float_sequence([1.0, bad_elem], "vals")

    def test_wind_points_valid_inputs(self) -> None:
        from lob_ballistics._api import WindPoint, _wind_points

        pts = _wind_points(
            [
                WindPoint(0, 90, 10),
                WindPoint(300.0, 180.0, 5.5, 12.0),
                {"range_ft": 600, "heading_deg": 270, "speed_mph": 8},
                {
                    "range_ft": 900.0,
                    "heading_deg": 0.0,
                    "speed_mph": 15.0,
                    "height_ft": None,
                },
                {
                    "range_ft": 1200.0,
                    "heading_deg": 45.0,
                    "speed_mph": 7.5,
                    "height_ft": 20.0,
                },
            ]
        )
        self.assertEqual(len(pts), 5)
        self.assertEqual(pts[0][:3], (0.0, 90.0, 10.0))
        self.assertTrue(math.isnan(pts[0][3]))
        self.assertEqual(pts[1], (300.0, 180.0, 5.5, 12.0))
        self.assertEqual(pts[2][:3], (600.0, 270.0, 8.0))
        self.assertTrue(math.isnan(pts[2][3]))
        self.assertEqual(pts[3][:3], (900.0, 0.0, 15.0))
        self.assertTrue(math.isnan(pts[3][3]))
        self.assertEqual(pts[4], (1200.0, 45.0, 7.5, 20.0))

    def test_wind_points_validation_errors(self) -> None:
        from lob_ballistics._api import WindPoint, _wind_points

        for bad_seq in ("abc", b"abc", {"range_ft": 0}, None, 123):
            with self.subTest(bad_seq=bad_seq):
                with self.assertRaises(TypeError):
                    _wind_points(bad_seq)

        for bad_item in ((0.0, 90.0, 10.0), 123, "wind", None):
            with self.subTest(bad_item=bad_item):
                with self.assertRaises(TypeError):
                    _wind_points([bad_item])

        # Missing required keys in Mapping
        for missing in (
            {"heading_deg": 90.0, "speed_mph": 10.0},
            {"range_ft": 0.0, "speed_mph": 10.0},
            {"range_ft": 0.0, "heading_deg": 90.0},
        ):
            with self.subTest(missing=missing):
                with self.assertRaises(ValueError):
                    _wind_points([missing])

        # Unknown keys in Mapping
        with self.assertRaises(ValueError):
            _wind_points(
                [
                    {
                        "range_ft": 0.0,
                        "heading_deg": 90.0,
                        "speed_mph": 10.0,
                        "extra": 1.0,
                    }
                ]
            )

        # Non-finite values in WindPoint (including explicit height_ft=nan)
        for bad_wp in (
            WindPoint(math.nan, 90.0, 10.0),
            WindPoint(0.0, math.inf, 10.0),
            WindPoint(0.0, 90.0, -math.inf),
            WindPoint(0.0, 90.0, 10.0, height_ft=math.nan),
            WindPoint(0.0, 90.0, 10.0, height_ft=math.inf),
        ):
            with self.subTest(bad_wp=bad_wp):
                with self.assertRaises(ValueError):
                    _wind_points([bad_wp])

        # Non-finite values in Mapping (including explicit height_ft=nan)
        for bad_map in (
            {"range_ft": math.nan, "heading_deg": 90.0, "speed_mph": 10.0},
            {"range_ft": 0.0, "heading_deg": math.inf, "speed_mph": 10.0},
            {"range_ft": 0.0, "heading_deg": 90.0, "speed_mph": -math.inf},
            {
                "range_ft": 0.0,
                "heading_deg": 90.0,
                "speed_mph": 10.0,
                "height_ft": math.nan,
            },
        ):
            with self.subTest(bad_map=bad_map):
                with self.assertRaises(ValueError):
                    _wind_points([bad_map])

        # Invalid field types in WindPoint and Mapping
        for bad_type_wp in (
            WindPoint(True, 90.0, 10.0),  # type: ignore[arg-type]
            WindPoint(0.0, "90", 10.0),  # type: ignore[arg-type]
            WindPoint(0.0, 90.0, 10.0, height_ft=False),  # type: ignore[arg-type]
        ):
            with self.subTest(bad_type_wp=bad_type_wp):
                with self.assertRaises(TypeError):
                    _wind_points([bad_type_wp])

        for bad_type_map in (
            {"range_ft": True, "heading_deg": 90.0, "speed_mph": 10.0},
            {"range_ft": 0.0, "heading_deg": 90.0, "speed_mph": "10"},
            {
                "range_ft": 0.0,
                "heading_deg": 90.0,
                "speed_mph": 10.0,
                "height_ft": "5",
            },
        ):
            with self.subTest(bad_type_map=bad_type_map):
                with self.assertRaises(TypeError):
                    _wind_points([bad_type_map])

    def test_ranges_to_feet_in_feet(self) -> None:
        from lob_ballistics._api import _ranges_to_feet

        self.assertEqual(_ranges_to_feet([], yards=False), [])
        self.assertEqual(
            _ranges_to_feet([0, 300, 0xFFFFFFFF], yards=False),
            [0, 300, 0xFFFFFFFF],
        )

        for bad_seq in ("100", b"100", {"a": 1}, None, 100):
            with self.subTest(bad_seq=bad_seq):
                with self.assertRaises(TypeError):
                    _ranges_to_feet(bad_seq, yards=False)

        for bad_type in (True, False, 100.0, "100", None):
            with self.subTest(bad_type=bad_type):
                with self.assertRaises(TypeError):
                    _ranges_to_feet([bad_type], yards=False)

        for bad_val in ([-1], [0x100000000], [300, 300], [600, 300]):
            with self.subTest(bad_val=bad_val):
                with self.assertRaises(ValueError):
                    _ranges_to_feet(bad_val, yards=False)

    def test_ranges_to_feet_in_yards(self) -> None:
        from lob_ballistics._api import _ranges_to_feet

        self.assertEqual(_ranges_to_feet([], yards=True), [])
        self.assertEqual(
            _ranges_to_feet([0, 0.5, 100, 100.5], yards=True),
            [0, 2, 300, 302],
        )

        for bad_type in (True, False, "100", None):
            with self.subTest(bad_type=bad_type):
                with self.assertRaises(TypeError):
                    _ranges_to_feet([bad_type], yards=True)

        for bad_val in (
            [-0.1],
            [math.nan],
            [math.inf],
            [-math.inf],
            [1e308],
            [0xFFFFFFFF / 3 + 1],
            [100, 100],
            [100, 100.1],  # both round to 300 feet -> not strictly ascending
            [200, 100],
        ):
            with self.subTest(bad_val=bad_val):
                with self.assertRaises(ValueError):
                    _ranges_to_feet(bad_val, yards=True)


if __name__ == "__main__":
    unittest.main()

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
