#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Tests for FFI bindings, conversion helpers, and public ``lob_ballistics`` exports."""

from __future__ import annotations

import ctypes
from importlib import metadata
import inspect
from pathlib import Path
import re
import tempfile
import unittest
from unittest import mock

_VOID_EXPORTS = frozenset(
    {
        "LobBuilderInit",
        "LobBuilderDestroy",
        "LobBuilderCopy",
        "LobBuilderBuild",
    }
)

_EXPECTED_EXPORTS = (
    "LobVersion",
    "LobBuilderSize",
    "LobContextSize",
    "LobBuilderInit",
    "LobBuilderDestroy",
    "LobBuilderCopy",
    "LobBuilderReset",
    "LobBuilderBallisticCoefficientPsi",
    "LobBuilderBCAtmosphere",
    "LobBuilderBCDragFunction",
    "LobBuilderDiameterInch",
    "LobBuilderMeplatDiameterInch",
    "LobBuilderBaseDiameterInch",
    "LobBuilderLengthInch",
    "LobBuilderNoseLengthInch",
    "LobBuilderTailLengthInch",
    "LobBuilderOgiveRtR",
    "LobBuilderSplineFitTable",
    "LobBuilderBCVelocityBands",
    "LobBuilderSplineCoefficients",
    "LobBuilderMassGrains",
    "LobBuilderInitialVelocityFps",
    "LobBuilderOpticHeightInches",
    "LobBuilderOpticLateralOffsetInches",
    "LobBuilderTwistInchesPerTurn",
    "LobBuilderZeroAngleMOA",
    "LobBuilderZeroAzimuthMOA",
    "LobBuilderZeroDistanceYds",
    "LobBuilderZeroImpactHeightInches",
    "LobBuilderAltitudeOfFiringSiteFt",
    "LobBuilderAirPressureInHg",
    "LobBuilderAltitudeOfBarometerFt",
    "LobBuilderTemperatureDegF",
    "LobBuilderAltitudeOfThermometerFt",
    "LobBuilderRelativeHumidityPercent",
    "LobBuilderWindHeading",
    "LobBuilderWindHeadingDeg",
    "LobBuilderWindSpeedFps",
    "LobBuilderWindSpeedMph",
    "LobBuilderWindProfile",
    "LobBuilderWindShearExponent",
    "LobBuilderAzimuthDeg",
    "LobBuilderLatitudeDeg",
    "LobBuilderRangeAngleDeg",
    "LobBuilderMinimumSpeed",
    "LobBuilderMinimumEnergy",
    "LobBuilderMaximumTime",
    "LobBuilderStepSize",
    "LobBuilderBuild",
    "LobContextError",
    "LobSolve",
    "LobSolveELR",
    "LobSolveInverse",
    "LobSolveInverseELR",
    "LobMoaToMil",
    "LobMoaToDeg",
    "LobMoaToIphy",
    "LobMoaToInch",
    "LobMilToMoa",
    "LobMilToDeg",
    "LobMilToIphy",
    "LobMilToInch",
    "LobDegToMoa",
    "LobDegToMil",
    "LobInchToMoa",
    "LobInchToMil",
    "LobInchToDeg",
    "LobJToFtLbs",
    "LobFtLbsToJ",
    "LobMToYd",
    "LobYdToFt",
    "LobMToFt",
    "LobFtToIn",
    "LobMmToIn",
    "LobCmToIn",
    "LobYdToM",
    "LobFtToM",
    "LobFtToYd",
    "LobInToMm",
    "LobInToCm",
    "LobInToFt",
    "LobPaToInHg",
    "LobMbarToInHg",
    "LobPsiToInHg",
    "LobLbsToGrain",
    "LobGToGrain",
    "LobKgToGrain",
    "LobKgSqMToPmsi",
    "LobFpsToMps",
    "LobMpsToFps",
    "LobKphToMph",
    "LobKnToMph",
    "LobMsToS",
    "LobUsToS",
    "LobSToMs",
    "LobSToUs",
    "LobDegCToDegF",
)


class FfiExportsTest(unittest.TestCase):
    def test_import_ffi_module(self) -> None:
        from lob_ballistics import _ffi

        self.assertIsNotNone(_ffi.lib)

    def test_all_exports_bound_with_signatures(self) -> None:
        from lob_ballistics import _ffi

        self.assertEqual(len(_EXPECTED_EXPORTS), 97)

        header = Path(__file__).resolve().parents[2] / "include" / "lob" / "lob.h"
        if header.is_file():
            text = header.read_text(encoding="utf-8")
            header_names = re.findall(
                r"LOB_EXPORT\s+extern\s+[^(]+\b(Lob\w+)\s*\(", text
            )
            self.assertEqual(tuple(header_names), _EXPECTED_EXPORTS)

        for name in _EXPECTED_EXPORTS:
            with self.subTest(symbol=name):
                fn = getattr(_ffi.lib, name)
                self.assertTrue(callable(fn))
                self.assertIsNotNone(fn.argtypes)
                if name in _VOID_EXPORTS:
                    self.assertIsNone(fn.restype)
                else:
                    self.assertIsNotNone(fn.restype)

    def test_struct_sizes(self) -> None:
        from lob_ballistics import _ffi

        self.assertEqual(ctypes.sizeof(_ffi.LobWindPointStruct), 32)
        self.assertEqual(_ffi.LobWindPointStruct.range_ft.offset, 0)
        self.assertEqual(_ffi.LobWindPointStruct.heading_deg.offset, 8)
        self.assertEqual(_ffi.LobWindPointStruct.speed_mph.offset, 16)
        self.assertEqual(_ffi.LobWindPointStruct.height_ft.offset, 24)

        double_align = ctypes.alignment(ctypes.c_double)
        velocity_offset = ((4 + double_align - 1) // double_align) * double_align
        energy_offset = velocity_offset + 8
        elevation_offset = (
            (energy_offset + 4 + double_align - 1) // double_align
        ) * double_align
        self.assertEqual(_ffi.LobOutputStruct.range.offset, 0)
        self.assertEqual(_ffi.LobOutputStruct.velocity.offset, velocity_offset)
        self.assertEqual(_ffi.LobOutputStruct.energy.offset, energy_offset)
        self.assertEqual(_ffi.LobOutputStruct.elevation.offset, elevation_offset)
        self.assertEqual(
            _ffi.LobOutputStruct.deflection.offset, elevation_offset + 8
        )
        self.assertEqual(
            _ffi.LobOutputStruct.time_of_flight.offset, elevation_offset + 16
        )
        self.assertEqual(
            _ffi.LobOutputStruct.mach.offset, elevation_offset + 24
        )
        self.assertEqual(
            ctypes.sizeof(_ffi.LobOutputStruct), elevation_offset + 32
        )

    def test_abi_semver_compatibility_rules(self) -> None:
        from lob_ballistics import _ffi

        self.assertTrue(_ffi._is_compatible_abi((0, 17, 0), (0, 17)))
        self.assertTrue(_ffi._is_compatible_abi((0, 17, 9), (0, 17)))
        self.assertFalse(_ffi._is_compatible_abi((0, 16, 0), (0, 17)))
        self.assertFalse(_ffi._is_compatible_abi((0, 18, 0), (0, 17)))
        self.assertFalse(_ffi._is_compatible_abi((1, 0, 0), (0, 17)))

        self.assertTrue(_ffi._is_compatible_abi((1, 0, 0), (1, 0)))
        self.assertTrue(_ffi._is_compatible_abi((1, 2, 3), (1, 0)))
        self.assertFalse(_ffi._is_compatible_abi((1, 0, 9), (1, 1)))
        self.assertFalse(_ffi._is_compatible_abi((2, 0, 0), (1, 0)))

        ok_lib = mock.MagicMock()
        ok_lib.LobVersion.return_value = b"0.17.0"
        _ffi._verify_abi(ok_lib, (0, 17))

        mismatch_lib = mock.MagicMock()
        mismatch_lib.LobVersion.return_value = b"0.18.0"
        with self.assertRaisesRegex(ImportError, "incompatible native library"):
            _ffi._verify_abi(mismatch_lib, (0, 17))

        post_1_mismatch = mock.MagicMock()
        post_1_mismatch.LobVersion.return_value = b"2.0.0"
        with self.assertRaisesRegex(ImportError, ">=1.1.0, <2.0.0"):
            _ffi._verify_abi(post_1_mismatch, (1, 1))

        null_lib = mock.MagicMock()
        null_lib.LobVersion.return_value = None
        with self.assertRaisesRegex(ImportError, "returned NULL"):
            _ffi._verify_abi(null_lib)

        bad_ver_lib = mock.MagicMock()
        bad_ver_lib.LobVersion.return_value = b"not-a-semver"
        with self.assertRaisesRegex(ImportError, "invalid native library version"):
            _ffi._verify_abi(bad_ver_lib)

        missing_lib = mock.MagicMock(spec=[])
        with self.assertRaisesRegex(ImportError, "missing LobVersion"):
            _ffi._verify_abi(missing_lib)

    def test_alloc_aligned_buffer_for_builder_and_context(self) -> None:
        from lob_ballistics import _ffi

        builder_size = _ffi.lib.LobBuilderSize()
        context_size = _ffi.lib.LobContextSize()
        self.assertGreater(builder_size, 0)
        self.assertGreater(context_size, 0)

        for size in (builder_size, context_size):
            with self.subTest(size=size):
                buf = _ffi.alloc_aligned_buffer(size)
                self.assertEqual(ctypes.addressof(buf) % 8, 0)
                self.assertGreaterEqual(ctypes.sizeof(buf), size)

    def test_basic_version_and_conversion_call(self) -> None:
        from lob_ballistics import _ffi

        version = _ffi.lib.LobVersion()
        self.assertIsInstance(version, bytes)
        self.assertRegex(version.decode("ascii"), r"^\d+\.\d+\.\d+$")
        self.assertAlmostEqual(_ffi.lib.LobYdToFt(100.0), 300.0, places=9)

    def test_builder_context_roundtrip_via_ffi(self) -> None:
        from lob_ballistics import _ffi

        builder_buf = _ffi.alloc_aligned_buffer(_ffi.lib.LobBuilderSize())
        ctx_buf = _ffi.alloc_aligned_buffer(_ffi.lib.LobContextSize())
        builder_ptr = ctypes.addressof(builder_buf)
        ctx_ptr = ctypes.addressof(ctx_buf)

        _ffi.lib.LobBuilderInit(builder_ptr)
        try:
            _ffi.lib.LobBuilderBallisticCoefficientPsi(builder_ptr, 0.25)
            _ffi.lib.LobBuilderInitialVelocityFps(builder_ptr, 2700)
            _ffi.lib.LobBuilderMassGrains(builder_ptr, 140.0)
            _ffi.lib.LobBuilderZeroDistanceYds(builder_ptr, 100.0)
            _ffi.lib.LobBuilderBuild(builder_ptr, ctx_ptr)
            self.assertEqual(_ffi.lib.LobContextError(ctx_ptr), 0)
        finally:
            _ffi.lib.LobBuilderDestroy(builder_ptr)

    def test_load_library_errors_and_platform_names(self) -> None:
        from lob_ballistics import _ffi

        with mock.patch.object(_ffi.sys, "platform", "win32"):
            self.assertEqual(_ffi._platform_lib_name(), "lob.dll")
        with mock.patch.object(_ffi.sys, "platform", "darwin"):
            self.assertEqual(_ffi._platform_lib_name(), "liblob.dylib")
        with mock.patch.object(_ffi.sys, "platform", "linux"):
            self.assertEqual(_ffi._platform_lib_name(), "liblob.so")

        with tempfile.TemporaryDirectory() as tmpdir:
            fake_mod = Path(tmpdir) / "_ffi.py"
            fake_mod.write_text("", encoding="utf-8")
            with mock.patch.object(_ffi, "__file__", str(fake_mod)):
                with self.assertRaises(ImportError):
                    _ffi._load_library()

                fake_lib = Path(tmpdir) / _ffi._platform_lib_name()
                fake_lib.write_text("not an elf binary", encoding="utf-8")
                with self.assertRaises(ImportError):
                    _ffi._load_library()

    def test_alloc_aligned_buffer_negative_raises(self) -> None:
        from lob_ballistics import _ffi

        with self.assertRaises(ValueError):
            _ffi.alloc_aligned_buffer(-1)


_EXPECTED_CONVERSIONS = (
    "moa_to_mil",
    "moa_to_deg",
    "moa_to_iphy",
    "moa_to_inch",
    "mil_to_moa",
    "mil_to_deg",
    "mil_to_iphy",
    "mil_to_inch",
    "deg_to_moa",
    "deg_to_mil",
    "inch_to_moa",
    "inch_to_mil",
    "inch_to_deg",
    "j_to_ft_lbs",
    "ft_lbs_to_j",
    "m_to_yd",
    "yd_to_ft",
    "m_to_ft",
    "ft_to_in",
    "mm_to_in",
    "cm_to_in",
    "yd_to_m",
    "ft_to_m",
    "ft_to_yd",
    "in_to_mm",
    "in_to_cm",
    "in_to_ft",
    "pa_to_in_hg",
    "mbar_to_in_hg",
    "psi_to_in_hg",
    "lbs_to_grain",
    "g_to_grain",
    "kg_to_grain",
    "kg_sq_m_to_pmsi",
    "fps_to_mps",
    "mps_to_fps",
    "kph_to_mph",
    "kn_to_mph",
    "ms_to_s",
    "us_to_s",
    "s_to_ms",
    "s_to_us",
    "deg_c_to_deg_f",
)


_BINARY_CONVERSIONS = frozenset(
    {
        "moa_to_inch",
        "mil_to_inch",
        "inch_to_moa",
        "inch_to_mil",
        "inch_to_deg",
    }
)


class ConvertExportsTest(unittest.TestCase):
    def test_all_43_conversions_exported(self) -> None:
        from lob_ballistics import _convert

        self.assertEqual(len(_EXPECTED_CONVERSIONS), 43)
        for name in _EXPECTED_CONVERSIONS:
            with self.subTest(name=name):
                fn = getattr(_convert, name)
                self.assertTrue(callable(fn))
                params = list(inspect.signature(fn).parameters)
                if name in _BINARY_CONVERSIONS:
                    self.assertEqual(params, ["value", "range_ft"])
                else:
                    self.assertEqual(params, ["value"])

    def test_known_identities(self) -> None:
        from lob_ballistics import _convert

        self.assertEqual(_convert.yd_to_ft(100), 300.0)
        self.assertEqual(_convert.ft_to_yd(300), 100.0)
        self.assertEqual(_convert.ft_to_in(1), 12.0)
        self.assertEqual(_convert.in_to_ft(12), 1.0)
        self.assertEqual(_convert.deg_c_to_deg_f(100), 212.0)
        self.assertEqual(_convert.deg_c_to_deg_f(0), 32.0)
        self.assertAlmostEqual(_convert.inch_to_moa(1, 100), 2.8648, delta=1e-3)
        self.assertAlmostEqual(
            _convert.inch_to_deg(1, 100),
            _convert.moa_to_deg(_convert.inch_to_moa(1, 100)),
            places=9,
        )
        self.assertEqual(_convert.moa_to_iphy(1.0), 1.047)
        self.assertAlmostEqual(
            _convert.mil_to_iphy(1.0),
            _convert.mil_to_moa(1.0) * 1.047,
            places=9,
        )
        self.assertEqual(_convert.lbs_to_grain(1), 7000.0)
        self.assertAlmostEqual(_convert.g_to_grain(1), 15.432358, delta=1e-4)
        self.assertAlmostEqual(_convert.kg_to_grain(1), 15432.358, delta=1e-2)
        self.assertAlmostEqual(_convert.pa_to_in_hg(101325), 29.9213, delta=1e-3)
        self.assertAlmostEqual(_convert.mbar_to_in_hg(1013.25), 29.9213, delta=1e-3)
        self.assertAlmostEqual(_convert.psi_to_in_hg(14.6959), 29.9213, delta=1e-3)
        self.assertAlmostEqual(_convert.kg_sq_m_to_pmsi(1.0), 703.069579639, places=9)
        self.assertAlmostEqual(_convert.kph_to_mph(100), 62.1371, delta=1e-3)
        self.assertAlmostEqual(_convert.kn_to_mph(100), 115.078, delta=1e-2)

    def test_conversion_round_trips(self) -> None:
        from lob_ballistics import _convert

        self.assertAlmostEqual(
            _convert.moa_to_inch(_convert.inch_to_moa(1, 100), 100),
            1.0,
            places=6,
        )
        self.assertAlmostEqual(
            _convert.mil_to_inch(_convert.inch_to_mil(2.5, 300), 300),
            2.5,
            places=6,
        )

        unary_pairs = (
            (_convert.moa_to_mil, _convert.mil_to_moa, 3.5),
            (_convert.moa_to_deg, _convert.deg_to_moa, 15.0),
            (_convert.mil_to_deg, _convert.deg_to_mil, 10.0),
            (_convert.j_to_ft_lbs, _convert.ft_lbs_to_j, 1500.0),
            (_convert.m_to_yd, _convert.yd_to_m, 100.0),
            (_convert.m_to_ft, _convert.ft_to_m, 100.0),
            (_convert.yd_to_ft, _convert.ft_to_yd, 100.0),
            (_convert.ft_to_in, _convert.in_to_ft, 10.0),
            (_convert.mm_to_in, _convert.in_to_mm, 25.4),
            (_convert.cm_to_in, _convert.in_to_cm, 10.0),
            (_convert.fps_to_mps, _convert.mps_to_fps, 2700.0),
            (_convert.ms_to_s, _convert.s_to_ms, 250.0),
            (_convert.us_to_s, _convert.s_to_us, 5000.0),
        )
        for forward, inverse, val in unary_pairs:
            with self.subTest(forward=forward.__name__, inverse=inverse.__name__):
                self.assertAlmostEqual(inverse(forward(val)), val, places=6)


_EXPECTED_PUBLIC_EXPORTS = (
    "Builder",
    "Context",
    "LobError",
    "ForwardRow",
    "InverseRow",
    "WindPoint",
    "DragFunction",
    "Atmosphere",
    "version",
    *_EXPECTED_CONVERSIONS,
)


class PublicExportsTest(unittest.TestCase):
    def test_public_all_and_imports(self) -> None:
        import lob_ballistics

        self.assertEqual(len(_EXPECTED_PUBLIC_EXPORTS), 52)
        self.assertEqual(
            sorted(lob_ballistics.__all__),
            sorted(_EXPECTED_PUBLIC_EXPORTS),
        )
        for name in _EXPECTED_PUBLIC_EXPORTS:
            with self.subTest(name=name):
                self.assertTrue(hasattr(lob_ballistics, name), name)

    def test_version_matches_semver_and_package_metadata(self) -> None:
        import lob_ballistics

        ver = lob_ballistics.version()
        self.assertRegex(ver, r"^\d+\.\d+\.\d+$")
        try:
            dist_ver = metadata.version("lob-ballistics")
        except metadata.PackageNotFoundError:
            pass
        else:
            self.assertEqual(ver, dist_ver)

    def test_public_conversion_smoke(self) -> None:
        import lob_ballistics

        self.assertEqual(lob_ballistics.yd_to_ft(100), 300.0)
        self.assertEqual(lob_ballistics.ft_to_yd(300), 100.0)
        self.assertAlmostEqual(
            lob_ballistics.inch_to_moa(1, 100), 2.8648, delta=1e-3
        )
        self.assertAlmostEqual(
            lob_ballistics.moa_to_inch(
                lob_ballistics.inch_to_moa(1, 100), 100
            ),
            1.0,
            places=6,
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
