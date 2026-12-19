#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Tests for ``LobError`` codes and early/build error reporting."""

from __future__ import annotations

import unittest


class ErrorHandlingTest(unittest.TestCase):
    def test_build_raises_lob_error_for_missing_initial_velocity(self) -> None:
        from lob_ballistics import Builder, LobError

        with Builder() as builder:
            builder.ballistic_coefficient_psi(0.243)
            builder.initial_velocity_fps(0)
            builder.zero_distance_yds(100)
            with self.assertRaises(LobError) as ctx:
                builder.build()
            self.assertEqual(ctx.exception.code, 14)

            for bad_mv in (-1.0, 65535.1):
                with self.subTest(bad_mv=bad_mv):
                    builder.initial_velocity_fps(bad_mv)
                    with self.assertRaises(LobError) as bad_ctx:
                        builder.build()
                    self.assertEqual(bad_ctx.exception.code, 14)

    def test_build_raises_lob_error_for_missing_ballistic_coefficient(self) -> None:
        from lob_ballistics import Builder, LobError

        with Builder() as builder:
            builder.initial_velocity_fps(2700)
            builder.zero_distance_yds(100)
            with self.assertRaises(LobError) as ctx:
                builder.build()
            self.assertEqual(ctx.exception.code, 7)

    def test_build_raises_lob_error_for_negative_ballistic_coefficient(self) -> None:
        from lob_ballistics import Builder, LobError

        with Builder() as builder:
            builder.ballistic_coefficient_psi(-0.243)
            builder.initial_velocity_fps(2700)
            builder.zero_distance_yds(100)
            with self.assertRaises(LobError) as ctx:
                builder.build()
            self.assertEqual(ctx.exception.code, 6)

    def test_every_error_code_0_to_37_formats_without_unknown(self) -> None:
        from lob_ballistics import LobError

        for code in range(38):
            with self.subTest(code=code):
                err = LobError(code)
                self.assertEqual(err.code, code)
                self.assertNotIn("UnknownError", str(err))

    def test_solve_ft_range_input_validation_errors(self) -> None:
        from lob_ballistics import Builder

        with Builder() as builder:
            builder.ballistic_coefficient_psi(0.243)
            builder.initial_velocity_fps(2700)
            builder.zero_distance_yds(100)
            with builder.build() as context:
                with self.assertRaises(ValueError):
                    context.solve_ft([100, 50])
                with self.assertRaises(ValueError):
                    context.solve_ft([-1])
                with self.assertRaises(TypeError):
                    context.solve_ft([1.5])  # type: ignore[list-item]
                with self.assertRaises(TypeError):
                    context.solve_ft("100")  # type: ignore[arg-type]

    def test_invalid_builder_inputs_rejected_early(self) -> None:
        from lob_ballistics import Builder

        with Builder() as builder:
            with self.assertRaises(ValueError):
                builder.wind_heading_clock(13)
            with self.assertRaises(ValueError):
                builder.wind_heading_clock(0)
            with self.assertRaises(ValueError):
                builder.bc_drag_function("G9")
            with self.assertRaises(ValueError):
                builder.bc_atmosphere("nope")
            with self.assertRaises(ValueError):
                builder.minimum_speed(70000)
            with self.assertRaises(ValueError):
                builder.spline_coefficients([1, 2])
            with self.assertRaises(ValueError):
                builder.bc_velocity_bands([2000], [0.25, 0.25])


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
