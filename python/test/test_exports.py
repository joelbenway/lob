#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Tests for the low-level ctypes FFI layer in ``lob_ballistics._ffi``."""

from __future__ import annotations

import ctypes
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
        self.assertGreaterEqual(ctypes.sizeof(_ffi.LobOutputStruct), 40)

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
