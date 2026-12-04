#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Validation tests for ``lob_ballistics`` scalar inputs and conversions."""

from __future__ import annotations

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
