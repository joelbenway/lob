# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Low-level ctypes FFI bindings for the ``lob`` C ABI."""

from __future__ import annotations

import ctypes
from pathlib import Path
import re
import sys
from typing import Any

EXPECTED_ABI_VERSION: tuple[int, int] = (0, 17)
_SEMVER_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)$", re.ASCII)


class LobWindPointStruct(ctypes.Structure):
    """Mirror of C ``LobWindPoint`` struct."""

    _fields_ = [
        ("range_ft", ctypes.c_double),
        ("heading_deg", ctypes.c_double),
        ("speed_mph", ctypes.c_double),
        ("height_ft", ctypes.c_double),
    ]


class LobOutputStruct(ctypes.Structure):
    """Mirror of C ``LobOutput`` struct."""

    _fields_ = [
        ("range", ctypes.c_uint32),
        ("energy", ctypes.c_uint32),
        ("velocity", ctypes.c_double),
        ("elevation", ctypes.c_double),
        ("deflection", ctypes.c_double),
        ("time_of_flight", ctypes.c_double),
        ("mach", ctypes.c_double),
    ]


def _platform_lib_name() -> str:
    if sys.platform == "win32":
        return "lob.dll"
    if sys.platform == "darwin":
        return "liblob.dylib"
    return "liblob.so"


def _load_library() -> ctypes.CDLL:
    path = Path(__file__).resolve().parent / _platform_lib_name()
    if not path.is_file():
        raise ImportError(
            f"lob_ballistics: failed to load native library at {path}: "
            "file not found"
        )
    try:
        return ctypes.CDLL(str(path))
    except OSError as exc:
        raise ImportError(
            f"lob_ballistics: failed to load native library at {path}: {exc}"
        ) from exc


def alloc_aligned_buffer(size: int) -> ctypes.Array[ctypes.c_uint64]:
    """Allocate an 8-byte aligned mutable buffer of at least ``size`` bytes."""
    if size < 0:
        raise ValueError(f"size must be non-negative, got {size}")
    return (ctypes.c_uint64 * ((size + 7) // 8))()


def _parse_version(version_str: str) -> tuple[int, int, int]:
    match = _SEMVER_RE.match(version_str)
    if match is None:
        raise ImportError(
            f"lob_ballistics: invalid native library version {version_str!r}"
        )
    return int(match.group(1)), int(match.group(2)), int(match.group(3))


def _is_compatible_abi(
    actual: tuple[int, int, int],
    expected: tuple[int, int] = EXPECTED_ABI_VERSION,
) -> bool:
    actual_major, actual_minor, _ = actual
    expected_major, expected_minor = expected
    if expected_major == 0:
        return actual_major == 0 and actual_minor == expected_minor
    return actual_major == expected_major and actual_minor >= expected_minor


def _verify_abi(
    library: ctypes.CDLL,
    expected: tuple[int, int] = EXPECTED_ABI_VERSION,
) -> None:
    try:
        version_fn = library.LobVersion
    except AttributeError as exc:
        raise ImportError(
            "lob_ballistics: native library is missing LobVersion"
        ) from exc
    version_fn.argtypes = []
    version_fn.restype = ctypes.c_char_p
    raw = version_fn()
    if raw is None:
        raise ImportError("lob_ballistics: LobVersion returned NULL")
    version_str = bytes(raw).decode("utf-8", errors="replace")
    parsed = _parse_version(version_str)
    if not _is_compatible_abi(parsed, expected):
        expected_major, expected_minor = expected
        if expected_major == 0:
            req = f"{expected_major}.{expected_minor}.x"
        else:
            req = (
                f">={expected_major}.{expected_minor}.0, "
                f"<{expected_major + 1}.0.0"
            )
        raise ImportError(
            f"lob_ballistics: incompatible native library version "
            f"{version_str!r} (expected {req})"
        )


def _bind(
    library: ctypes.CDLL,
    name: str,
    argtypes: list[Any],
    restype: Any,
) -> None:
    fn = getattr(library, name)
    fn.argtypes = argtypes
    fn.restype = restype


def _configure_prototypes(library: ctypes.CDLL) -> None:
    c_float_p = ctypes.POINTER(ctypes.c_float)
    c_uint32_p = ctypes.POINTER(ctypes.c_uint32)
    wind_point_p = ctypes.POINTER(LobWindPointStruct)
    output_p = ctypes.POINTER(LobOutputStruct)

    _bind(library, "LobVersion", [], ctypes.c_char_p)
    _bind(library, "LobBuilderSize", [], ctypes.c_size_t)
    _bind(library, "LobContextSize", [], ctypes.c_size_t)
    _bind(library, "LobContextError", [ctypes.c_void_p], ctypes.c_uint8)
    for name in (
        "LobContextSpeedOfSoundFps",
        "LobContextAirDensityLbsPerCuFt",
        "LobContextGravityFpsSq",
        "LobContextZeroAngleMoa",
        "LobContextZeroAzimuthMoa",
        "LobContextStabilityFactor",
        "LobContextAerodynamicJumpMoa",
    ):
        _bind(library, name, [ctypes.c_void_p], ctypes.c_double)
    _bind(
        library,
        "LobContextSplineCoefficients",
        [ctypes.c_void_p, c_float_p, ctypes.c_size_t],
        ctypes.c_size_t,
    )

    _bind(library, "LobBuilderInit", [ctypes.c_void_p], None)
    _bind(library, "LobBuilderDestroy", [ctypes.c_void_p], None)
    _bind(
        library, "LobBuilderCopy", [ctypes.c_void_p, ctypes.c_void_p], None
    )
    _bind(library, "LobBuilderReset", [ctypes.c_void_p], ctypes.c_void_p)
    _bind(
        library, "LobBuilderBuild", [ctypes.c_void_p, ctypes.c_void_p], None
    )

    for name in (
        "LobBuilderBCAtmosphere",
        "LobBuilderBCDragFunction",
        "LobBuilderWindHeading",
        "LobBuilderWindOrigin",
    ):
        _bind(
            library, name, [ctypes.c_void_p, ctypes.c_uint8], ctypes.c_void_p
        )

    for name in (
        "LobBuilderMinimumSpeed",
        "LobBuilderMinimumEnergy",
        "LobBuilderStepSize",
    ):
        _bind(
            library, name, [ctypes.c_void_p, ctypes.c_uint16], ctypes.c_void_p
        )

    for name in (
        "LobBuilderSplineFitTable",
        "LobBuilderBCVelocityBands",
    ):
        _bind(
            library,
            name,
            [ctypes.c_void_p, c_float_p, c_float_p, ctypes.c_size_t],
            ctypes.c_void_p,
        )

    _bind(
        library,
        "LobBuilderSplineCoefficients",
        [ctypes.c_void_p, c_float_p],
        ctypes.c_void_p,
    )
    for name in (
        "LobBuilderWindProfile",
        "LobBuilderWindProfileOrigin",
    ):
        _bind(
            library,
            name,
            [ctypes.c_void_p, wind_point_p, ctypes.c_size_t],
            ctypes.c_void_p,
        )

    for name in (
        "LobBuilderBallisticCoefficientPsi",
        "LobBuilderDiameterInch",
        "LobBuilderMeplatDiameterInch",
        "LobBuilderBaseDiameterInch",
        "LobBuilderLengthInch",
        "LobBuilderNoseLengthInch",
        "LobBuilderTailLengthInch",
        "LobBuilderOgiveRtR",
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
        "LobBuilderWindHeadingDeg",
        "LobBuilderWindOriginDeg",
        "LobBuilderWindSpeedFps",
        "LobBuilderWindSpeedMph",
        "LobBuilderWindShearExponent",
        "LobBuilderAzimuthDeg",
        "LobBuilderLatitudeDeg",
        "LobBuilderRangeAngleDeg",
        "LobBuilderMaximumTime",
    ):
        _bind(
            library, name, [ctypes.c_void_p, ctypes.c_double], ctypes.c_void_p
        )

    for name in (
        "LobSolve",
        "LobSolveELR",
        "LobSolveInverse",
        "LobSolveInverseELR",
    ):
        _bind(
            library,
            name,
            [ctypes.c_void_p, c_uint32_p, output_p, ctypes.c_size_t],
            ctypes.c_size_t,
        )

    for name in (
        "LobMoaToInch",
        "LobMilToInch",
        "LobInchToMoa",
        "LobInchToMil",
        "LobInchToDeg",
    ):
        _bind(
            library,
            name,
            [ctypes.c_double, ctypes.c_double],
            ctypes.c_double,
        )

    for name in (
        "LobMoaToMil",
        "LobMoaToDeg",
        "LobMoaToIphy",
        "LobMilToMoa",
        "LobMilToDeg",
        "LobMilToIphy",
        "LobDegToMoa",
        "LobDegToMil",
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
    ):
        _bind(library, name, [ctypes.c_double], ctypes.c_double)


lib: ctypes.CDLL = _load_library()
_verify_abi(lib)
_configure_prototypes(lib)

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
