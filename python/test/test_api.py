#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Integration and behavioral tests for ``lob_ballistics`` public API."""

from __future__ import annotations

from dataclasses import FrozenInstanceError
import gc
import math
import unittest


def _make_308_builder():
    from lob_ballistics import Builder, DragFunction

    return (
        Builder()
        .ballistic_coefficient_psi(0.243)
        .bc_drag_function(DragFunction.G7)
        .diameter_inch(0.308)
        .mass_grains(168)
        .initial_velocity_fps(2700)
        .zero_distance_yds(100)
    )


class PublicApiTest(unittest.TestCase):
    def test_builder_chainability_and_all_41_setters(self) -> None:
        from lob_ballistics import Atmosphere, Builder, DragFunction, WindPoint

        with Builder() as builder:
            self.assertIs(builder.ballistic_coefficient_psi(0.243), builder)
            self.assertIs(builder.bc_atmosphere(Atmosphere.ICAO), builder)
            self.assertIs(builder.bc_drag_function(DragFunction.G7), builder)
            self.assertIs(builder.diameter_inch(0.308), builder)
            self.assertIs(builder.meplat_diameter_inch(0.06), builder)
            self.assertIs(builder.base_diameter_inch(0.26), builder)
            self.assertIs(builder.length_inch(1.2), builder)
            self.assertIs(builder.nose_length_inch(0.6), builder)
            self.assertIs(builder.tail_length_inch(0.2), builder)
            self.assertIs(builder.ogive_rt_r(0.8), builder)
            self.assertIs(
                builder.mach_vs_drag_table([0.5, 2.5], [0.2, 0.3]), builder
            )
            self.assertIs(
                builder.bc_velocity_bands([2000, 3000], [0.24, 0.25]), builder
            )
            self.assertIs(builder.spline_coefficients([0.1] * 60), builder)
            self.assertIs(builder.mass_grains(168), builder)
            self.assertIs(builder.initial_velocity_fps(2700), builder)
            self.assertIs(builder.optic_height_inches(1.5), builder)
            self.assertIs(builder.optic_lateral_offset_inches(0.0), builder)
            self.assertIs(builder.twist_inches_per_turn(10.0), builder)
            self.assertIs(builder.zero_angle_moa(3.0), builder)
            self.assertIs(builder.zero_azimuth_moa(0.0), builder)
            self.assertIs(builder.zero_distance_yds(100.0), builder)
            self.assertIs(builder.zero_impact_height_inches(0.0), builder)
            self.assertIs(builder.altitude_of_firing_site_ft(0.0), builder)
            self.assertIs(builder.air_pressure_in_hg(29.92), builder)
            self.assertIs(builder.altitude_of_barometer_ft(0.0), builder)
            self.assertIs(builder.temperature_deg_f(59.0), builder)
            self.assertIs(builder.altitude_of_thermometer_ft(0.0), builder)
            self.assertIs(builder.relative_humidity_percent(50.0), builder)
            self.assertIs(builder.wind_heading_clock(3), builder)
            self.assertIs(builder.wind_heading_deg(90.0), builder)
            self.assertIs(builder.wind_speed_fps(10.0), builder)
            self.assertIs(builder.wind_speed_mph(10.0), builder)
            self.assertIs(
                builder.wind_profile([WindPoint(0.0, 90.0, 10.0)]), builder
            )
            self.assertIs(builder.wind_shear_exponent(0.143), builder)
            self.assertIs(builder.azimuth_deg(90.0), builder)
            self.assertIs(builder.latitude_deg(45.0), builder)
            self.assertIs(builder.range_angle_deg(0.0), builder)
            self.assertIs(builder.minimum_speed(500), builder)
            self.assertIs(builder.minimum_energy(100), builder)
            self.assertIs(builder.maximum_time(5.0), builder)
            self.assertIs(builder.step_size(36), builder)
            self.assertIs(builder.reset(), builder)

    def test_context_manager_and_canonical_308_g7_solve(self) -> None:
        from lob_ballistics import ForwardRow

        with _make_308_builder() as builder:
            with builder.build() as context:
                rows = context.solve_yds([0, 100, 200, 300])
                self.assertEqual(len(rows), 4)
                self.assertEqual([r.range_yds for r in rows], [0, 100, 200, 300])
                for row in rows:
                    self.assertIsInstance(row, ForwardRow)
                    self.assertIs(type(row.range_ft), int)
                    self.assertIs(type(row.range_yds), float)
                    self.assertIs(type(row.velocity_fps), float)
                    self.assertIs(type(row.energy_ft_lbs), int)
                    self.assertIs(type(row.elevation_inch), float)
                    self.assertIs(type(row.deflection_inch), float)
                    self.assertIs(type(row.time_of_flight_sec), float)
                    self.assertIs(type(row.mach), float)
                    self.assertGreater(row.velocity_fps, 0.0)
                    self.assertGreater(row.mach, 0.0)
                    self.assertTrue(math.isfinite(row.velocity_fps))
                    self.assertTrue(math.isfinite(row.mach))
                    self.assertTrue(math.isfinite(row.elevation_inch))
                    self.assertTrue(math.isfinite(row.deflection_inch))
                    self.assertTrue(math.isfinite(row.time_of_flight_sec))
                for idx in range(1, len(rows)):
                    self.assertLess(
                        rows[idx].velocity_fps, rows[idx - 1].velocity_fps
                    )
                with self.assertRaises(FrozenInstanceError):
                    rows[0].range_ft = 999  # type: ignore[misc]

    def test_solve_ft_matches_solve_yds(self) -> None:
        with _make_308_builder() as builder:
            with builder.build() as context:
                feet = context.solve_ft([0, 300, 600, 900])
                yards = context.solve_yds([0, 100, 200, 300])
                self.assertEqual(feet, yards)

    def test_inverse_and_elr_solves(self) -> None:
        from lob_ballistics import InverseRow

        with _make_308_builder() as builder:
            with builder.build() as context:
                inv = context.solve_inverse_yds([0, 100, 200, 300])
                self.assertEqual(len(inv), 4)
                self.assertEqual(inv[0].elevation_moa, 0.0)
                self.assertEqual(inv[0].deflection_moa, 0.0)
                for row in inv:
                    self.assertIsInstance(row, InverseRow)
                    self.assertIs(type(row.range_ft), int)
                    self.assertIs(type(row.velocity_fps), float)
                    self.assertIs(type(row.energy_ft_lbs), int)
                    self.assertIs(type(row.elevation_moa), float)
                    self.assertIs(type(row.deflection_moa), float)
                    self.assertIs(type(row.time_of_flight_sec), float)
                    self.assertIs(type(row.mach), float)
                    self.assertGreater(row.mach, 0.0)
                with self.assertRaises(FrozenInstanceError):
                    inv[0].elevation_moa = 1.0  # type: ignore[misc]

                inv_ft = context.solve_inverse_ft([0, 300, 600, 900])
                self.assertEqual(inv_ft, inv)

                fast = context.solve_yds([0, 100, 200, 300])
                elr = context.solve_elr_yds([0, 100, 200, 300])
                self.assertEqual(len(elr), len(fast))
                for f_row, e_row in zip(fast, elr):
                    self.assertEqual(e_row.range_yds, f_row.range_yds)
                    self.assertLessEqual(
                        abs(e_row.velocity_fps - f_row.velocity_fps), 1
                    )
                    self.assertTrue(math.isfinite(e_row.elevation_inch))
                self.assertEqual(
                    context.solve_elr_ft([0, 300, 600, 900]), elr
                )

                inv_elr = context.solve_inverse_elr_yds([0, 100, 200, 300])
                self.assertEqual(len(inv_elr), 4)
                self.assertEqual(inv_elr[0].elevation_moa, 0.0)
                self.assertEqual(inv_elr[0].deflection_moa, 0.0)
                for c_row, e_row in zip(inv[1:], inv_elr[1:]):
                    self.assertLess(
                        abs(e_row.elevation_moa - c_row.elevation_moa), 0.5
                    )

                unreachable = context.solve_inverse_elr_ft([300, 50000])
                self.assertEqual(len(unreachable), 1)
                self.assertTrue(math.isfinite(unreachable[0].elevation_moa))
                self.assertEqual(context.solve_inverse_elr_ft([50000]), [])

    def test_optic_lateral_offset_row_0_deflection(self) -> None:
        from lob_ballistics import Builder

        with Builder() as builder:
            builder.initial_velocity_fps(2750)
            builder.ballistic_coefficient_psi(0.372)
            builder.zero_distance_yds(100)
            builder.optic_height_inches(1.5)
            builder.optic_lateral_offset_inches(1.5)
            with builder.build() as context:
                [row0] = context.solve_yds([0])
                self.assertEqual(row0.elevation_inch, -1.5)
                self.assertEqual(row0.deflection_inch, -1.5)

    def test_fall_short_and_large_range_list(self) -> None:
        with _make_308_builder() as builder:
            with builder.build() as context:
                short_rows = context.solve_ft([50000])
                self.assertEqual(len(short_rows), 1)
                self.assertLess(short_rows[0].range_ft, 50000)

                big_ranges = range(200_000)
                big_rows = context.solve_ft(big_ranges)
                self.assertGreater(len(big_rows), 0)
                self.assertLessEqual(len(big_rows), 200_000)

    def test_repeated_build_reset_and_switching_drag_modes(self) -> None:
        from lob_ballistics import Atmosphere, Builder, DragFunction

        with _make_308_builder() as builder:
            builder.bc_atmosphere(Atmosphere.ICAO)
            builder.bc_velocity_bands([2000, 3000], [0.24, 0.24])
            with builder.build() as first:
                first_row = first.solve_yds([300])[0]

            builder.bc_velocity_bands([2000, 3000], [0.26, 0.26])
            with builder.build() as second:
                second_row = second.solve_yds([300])[0]

            self.assertNotEqual(
                first_row.elevation_inch, second_row.elevation_inch
            )

            # Switch to custom mach-vs-drag table
            builder.mach_vs_drag_table(
                [0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 5.0],
                [0.14, 0.14, 0.38, 0.36, 0.32, 0.27, 0.22],
            )
            with builder.build() as custom_ctx:
                self.assertEqual(len(custom_ctx.solve_yds([100, 300])), 2)

            # Switch to native spline coefficients (60 floats)
            coefs = [0.0] * 60
            for seg in range(15):
                coefs[seg * 4] = 0.25
            builder.spline_coefficients(coefs)
            with builder.build() as spline_ctx:
                self.assertEqual(len(spline_ctx.solve_yds([100, 300])), 2)

            # Reset restores defaults
            builder.reset()
            builder.ballistic_coefficient_psi(0.243)
            builder.bc_drag_function(DragFunction.G7)
            builder.diameter_inch(0.308)
            builder.mass_grains(168)
            builder.initial_velocity_fps(2700)
            builder.zero_distance_yds(100)
            with builder.build() as after_reset:
                self.assertEqual(len(after_reset.solve_yds([100])), 1)

        # Avoid unused import warning for Builder in type-only setups
        self.assertIsNotNone(Builder)

    def test_failed_array_replacement_preserves_prior_buffers(self) -> None:
        from lob_ballistics import WindPoint

        with _make_308_builder() as builder:
            builder.bc_velocity_bands([2000, 3000], [0.24, 0.24])
            builder.wind_profile(
                [
                    WindPoint(0.0, 90.0, 10.0, height_ft=5.0),
                    WindPoint(900.0, 90.0, 12.0, height_ft=10.0),
                ]
            )
            with builder.build() as baseline_ctx:
                baseline = baseline_ctx.solve_yds([100, 300])

            with self.assertRaises(ValueError):
                builder.bc_velocity_bands([2000.0, 3000.0], [0.24])
            with self.assertRaises(ValueError):
                builder.mach_vs_drag_table([1.0], [0.2, 0.3])
            with self.assertRaises(ValueError):
                builder.spline_coefficients([0.1, 0.2])
            with self.assertRaises(ValueError):
                builder.wind_profile([{"range_ft": 0.0}])

            with builder.build() as after_fail_ctx:
                after_fail = after_fail_ctx.solve_yds([100, 300])
            self.assertEqual(after_fail, baseline)

    def test_wind_profile_windpoint_and_dict_parity(self) -> None:
        from lob_ballistics import WindPoint

        with _make_308_builder() as b1:
            b1.wind_shear_exponent(0.2)
            b1.wind_profile(
                [
                    WindPoint(0.0, 90.0, 10.0),
                    WindPoint(1000.0, 90.0, 10.0, height_ft=10.0),
                ]
            )
            with b1.build() as ctx1:
                rows1 = ctx1.solve_yds([100, 200, 300])

        with _make_308_builder() as b2:
            b2.wind_shear_exponent(0.2)
            b2.wind_profile(
                [
                    {"range_ft": 0.0, "origin_deg": 90.0, "speed_mph": 10.0},
                    {
                        "range_ft": 1000.0,
                        "origin_deg": 90.0,
                        "speed_mph": 10.0,
                        "height_ft": 10.0,
                    },
                ]
            )
            with b2.build() as ctx2:
                rows2 = ctx2.solve_yds([100, 200, 300])

        with _make_308_builder() as b3:
            b3.wind_shear_exponent(0.2)
            b3.wind_profile(
                [
                    WindPoint(0.0, 90.0, 10.0, height_ft=1.0),
                    WindPoint(1000.0, 90.0, 10.0, height_ft=10.0),
                ]
            )
            with b3.build() as ctx3:
                rows3 = ctx3.solve_yds([100, 200, 300])

        self.assertEqual(rows1, rows2)
        self.assertEqual(rows1, rows3)

    def test_direct_context_construction_raises_type_error(self) -> None:
        from lob_ballistics import Context

        with self.assertRaises(TypeError):
            Context(None, None)  # type: ignore[arg-type]

    def test_gc_finalizer_destroys_unclosed_builder_without_leak(self) -> None:
        from lob_ballistics import Builder, WindPoint

        def build_and_drop() -> None:
            b = (
                Builder()
                .ballistic_coefficient_psi(0.243)
                .initial_velocity_fps(2700)
                .zero_distance_yds(100)
                .bc_velocity_bands([2000, 3000], [0.24, 0.25])
                .wind_profile([WindPoint(0.0, 90.0, 10.0)])
            )
            with b.build() as ctx:
                self.assertEqual(len(ctx.solve_yds([100])), 1)

        for _ in range(10):
            build_and_drop()
        gc.collect()

    def test_fractional_initial_velocity_and_arrival_mach(self) -> None:
        from lob_ballistics import Builder, DragFunction

        def solve_mv(mv: float):
            with (
                Builder()
                .ballistic_coefficient_psi(0.243)
                .bc_drag_function(DragFunction.G7)
                .diameter_inch(0.308)
                .mass_grains(168.0)
                .initial_velocity_fps(mv)
                .zero_distance_yds(100.0)
                .build()
            ) as ctx:
                return ctx.solve_yds([0, 500]), ctx.solve_inverse_yds([0, 500])

        fwd_a, _ = solve_mv(2700.0)
        fwd_b, inv_b = solve_mv(2700.5)
        self.assertEqual(fwd_b[0].velocity_fps, 2700.5)
        self.assertGreater(fwd_b[1].velocity_fps, fwd_a[1].velocity_fps)
        self.assertGreater(fwd_b[1].elevation_inch, fwd_a[1].elevation_inch)
        self.assertGreater(fwd_b[1].mach, fwd_a[1].mach)
        self.assertAlmostEqual(inv_b[1].velocity_fps, fwd_b[1].velocity_fps)
        self.assertAlmostEqual(inv_b[1].mach, fwd_b[1].mach)

        # Steep upward ELR shot lowers local speed of sound at altitude.
        with (
            Builder()
            .ballistic_coefficient_psi(0.243)
            .bc_drag_function(DragFunction.G7)
            .initial_velocity_fps(2700.5)
            .zero_angle_moa(1800.0)
            .build()
        ) as elr_ctx:
            [elr_row] = elr_ctx.solve_elr_yds([1000])
            [flat_row] = elr_ctx.solve_yds([1000])
            sos = elr_ctx.speed_of_sound_fps
            self.assertEqual(elr_row.mach, elr_row.velocity_fps / sos)
            self.assertEqual(flat_row.mach, flat_row.velocity_fps / sos)

    def test_builder_reuse_and_context_snapshot_independence(self) -> None:
        from lob_ballistics import WindPoint

        with _make_308_builder() as builder:
            builder.wind_heading_deg(90.0).wind_speed_mph(10.0)
            ctx1 = builder.build()
            try:
                baseline1 = ctx1.solve_yds([100, 300])

                # Mutate builder options, bands, and wind profile and rebuild.
                builder.initial_velocity_fps(2850)
                builder.bc_velocity_bands([2000, 3000], [0.28, 0.28])
                builder.wind_profile([WindPoint(0.0, 270.0, 15.0)])
                with builder.build() as ctx2:
                    rows2 = ctx2.solve_yds([100, 300])
                    self.assertNotEqual(rows2, baseline1)

                # Resetting and closing builder must not affect ctx1.
                builder.reset()
                builder.close()
                self.assertEqual(ctx1.solve_yds([100, 300]), baseline1)
            finally:
                ctx1.close()

    def test_wind_heading_clock_matches_deg(self) -> None:
        with _make_308_builder() as b_clock:
            b_clock.wind_heading_clock(3).wind_speed_mph(10.0)
            with b_clock.build() as ctx_clock:
                rows_clock = ctx_clock.solve_yds([300])

        with _make_308_builder() as b_deg:
            b_deg.wind_heading_deg(90.0).wind_speed_mph(10.0)
            with b_deg.build() as ctx_deg:
                rows_deg = ctx_deg.solve_yds([300])

        self.assertEqual(rows_clock, rows_deg)

    def test_context_accessors_and_spline_round_trip(self) -> None:
        import math
        from lob_ballistics import Builder

        with _make_308_builder() as b:
            b.length_inch(1.38).twist_inches_per_turn(8.0)
            b.wind_heading_clock(3).wind_speed_mph(10.0)
            b.altitude_of_firing_site_ft(5000.0).temperature_deg_f(20.0)
            b.relative_humidity_percent(80.0)
            with b.build() as ctx:
                sos = ctx.speed_of_sound_fps
                self.assertTrue(math.isfinite(sos))
                self.assertNotEqual(sos, 1116.45)
                self.assertGreater(ctx.air_density_lbs_per_cu_ft, 0.0)
                self.assertTrue(math.isfinite(ctx.gravity_fps_sq))
                za = ctx.zero_angle_moa
                zaz = ctx.zero_azimuth_moa
                self.assertTrue(math.isfinite(za))
                self.assertTrue(math.isfinite(zaz))
                self.assertTrue(math.isfinite(ctx.stability_factor))
                self.assertTrue(math.isfinite(ctx.aerodynamic_jump_moa))
                coefs = ctx.spline_coefficients()
                self.assertIsInstance(coefs, list)
                self.assertEqual(len(coefs), 60)
                expected = ctx.solve_yds([0, 300, 600])
                saved = list(coefs)

            self.assertEqual(coefs, saved)
            with self.assertRaises(RuntimeError):
                _ = ctx.speed_of_sound_fps
            with self.assertRaises(RuntimeError):
                _ = ctx.air_density_lbs_per_cu_ft
            with self.assertRaises(RuntimeError):
                _ = ctx.gravity_fps_sq
            with self.assertRaises(RuntimeError):
                _ = ctx.zero_angle_moa
            with self.assertRaises(RuntimeError):
                _ = ctx.zero_azimuth_moa
            with self.assertRaises(RuntimeError):
                _ = ctx.stability_factor
            with self.assertRaises(RuntimeError):
                _ = ctx.aerodynamic_jump_moa
            with self.assertRaises(RuntimeError):
                ctx.spline_coefficients()

        with Builder() as rebuilt:
            rebuilt.spline_coefficients(coefs)
            rebuilt.diameter_inch(0.308).mass_grains(168.0)
            rebuilt.length_inch(1.38).twist_inches_per_turn(8.0)
            rebuilt.initial_velocity_fps(2700.0)
            rebuilt.zero_angle_moa(za).zero_azimuth_moa(zaz)
            rebuilt.wind_heading_clock(3).wind_speed_mph(10.0)
            rebuilt.altitude_of_firing_site_ft(5000.0).temperature_deg_f(20.0)
            rebuilt.relative_humidity_percent(80.0)
            with rebuilt.build() as ctx2:
                got = ctx2.solve_yds([0, 300, 600])
        self.assertEqual(got[2].velocity_fps, expected[2].velocity_fps)
        self.assertEqual(got[2].time_of_flight_sec, expected[2].time_of_flight_sec)

        with Builder() as plain:
            plain.ballistic_coefficient_psi(0.243).initial_velocity_fps(2700.0)
            plain.zero_angle_moa(5.0)
            with plain.build() as ctx_plain:
                self.assertTrue(math.isnan(ctx_plain.stability_factor))
                self.assertEqual(ctx_plain.aerodynamic_jump_moa, 0.0)

    def test_wind_origin_equivalences(self) -> None:
        from lob_ballistics import WindPoint

        with _make_308_builder() as b_orig, _make_308_builder() as b_head:
            b_orig.wind_origin_clock(12).wind_speed_mph(10.0)
            b_head.wind_heading_clock(6).wind_speed_mph(10.0)
            with b_orig.build() as c1, b_head.build() as c2:
                self.assertEqual(c1.solve_yds([300]), c2.solve_yds([300]))

        with _make_308_builder() as b_orig, _make_308_builder() as b_head:
            b_orig.wind_origin_deg(90.0).wind_speed_mph(10.0)
            b_head.wind_heading_deg(270.0).wind_speed_mph(10.0)
            with b_orig.build() as c1, b_head.build() as c2:
                self.assertEqual(c1.solve_yds([300]), c2.solve_yds([300]))

        with _make_308_builder() as b_orig, _make_308_builder() as b_unif:
            b_orig.wind_profile([WindPoint(0.0, 90.0, 10.0, 5.0)])
            b_unif.wind_origin_deg(90.0).wind_speed_mph(10.0)
            with b_orig.build() as c1, b_unif.build() as c2:
                self.assertEqual(c1.solve_yds([0, 300]), c2.solve_yds([0, 300]))
                self.assertLess(c1.solve_yds([300])[0].deflection_inch, 0.0)

        from lob_ballistics import LobError

        with _make_308_builder() as b_bad:
            b_bad.wind_origin_deg(360.1).wind_speed_mph(10.0)
            with self.assertRaises(LobError):
                b_bad.build()
        with _make_308_builder() as b_bad_h:
            b_bad_h.wind_heading_deg(-360.1).wind_speed_mph(10.0)
            with self.assertRaises(LobError):
                b_bad_h.build()
        with _make_308_builder() as b_legacy:
            with self.assertRaises((TypeError, ValueError)):
                b_legacy.wind_profile(
                    [
                        {  # type: ignore[list-item]
                            "range_ft": 0.0,
                            "heading_deg": 90.0,
                            "speed_mph": 10.0,
                        }
                    ]
                )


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
