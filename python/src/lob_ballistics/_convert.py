# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Scalar validation and unit conversion helpers."""

from __future__ import annotations

from collections.abc import Callable
import math

from . import _ffi

# @addtogroup api_python
# @{

# @cond INTERNAL


def finite_float(value: object, name: str) -> float:
    """Validate that ``value`` is a finite real number and return a ``float``."""
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise TypeError(f"lob: {name} must be a number")
    try:
        f = float(value)
    except OverflowError as exc:
        raise ValueError(f"lob: {name} must be a finite number") from exc
    if not math.isfinite(f):
        raise ValueError(f"lob: {name} must be a finite number")
    return f


def _unary(c_fn: Callable[[float], float], value: float) -> float:
    return float(c_fn(finite_float(value, "value")))


def _binary_range(
    c_fn: Callable[[float, float], float], value: float, range_ft: float
) -> float:
    return float(
        c_fn(finite_float(value, "value"), finite_float(range_ft, "range_ft"))
    )
# @endcond


def moa_to_mil(value: float) -> float:
    """Convert minutes of angle (MOA) to milliradians (MIL)."""
    return _unary(_ffi.lib.LobMoaToMil, value)


def moa_to_deg(value: float) -> float:
    """Convert minutes of angle (MOA) to degrees."""
    return _unary(_ffi.lib.LobMoaToDeg, value)


def moa_to_iphy(value: float) -> float:
    """Convert minutes of angle (MOA) to inches per hundred yards (IPHY)."""
    return _unary(_ffi.lib.LobMoaToIphy, value)


def moa_to_inch(value: float, range_ft: float) -> float:
    """Convert minutes of angle (MOA) to projected inches at `range_ft`."""
    return _binary_range(_ffi.lib.LobMoaToInch, value, range_ft)


def mil_to_moa(value: float) -> float:
    """Convert milliradians (MIL) to minutes of angle (MOA)."""
    return _unary(_ffi.lib.LobMilToMoa, value)


def mil_to_deg(value: float) -> float:
    """Convert milliradians (MIL) to degrees."""
    return _unary(_ffi.lib.LobMilToDeg, value)


def mil_to_iphy(value: float) -> float:
    """Convert milliradians (MIL) to inches per hundred yards (IPHY)."""
    return _unary(_ffi.lib.LobMilToIphy, value)


def mil_to_inch(value: float, range_ft: float) -> float:
    """Convert milliradians (MIL) to projected inches at `range_ft`."""
    return _binary_range(_ffi.lib.LobMilToInch, value, range_ft)


def deg_to_moa(value: float) -> float:
    """Convert degrees to minutes of angle (MOA)."""
    return _unary(_ffi.lib.LobDegToMoa, value)


def deg_to_mil(value: float) -> float:
    """Convert degrees to milliradians (MIL)."""
    return _unary(_ffi.lib.LobDegToMil, value)


def inch_to_moa(value: float, range_ft: float) -> float:
    """Convert projected inches at `range_ft` to minutes of angle (MOA)."""
    return _binary_range(_ffi.lib.LobInchToMoa, value, range_ft)


def inch_to_mil(value: float, range_ft: float) -> float:
    """Convert projected inches at `range_ft` to milliradians (MIL)."""
    return _binary_range(_ffi.lib.LobInchToMil, value, range_ft)


def inch_to_deg(value: float, range_ft: float) -> float:
    """Convert projected inches at `range_ft` to degrees."""
    return _binary_range(_ffi.lib.LobInchToDeg, value, range_ft)


def j_to_ft_lbs(value: float) -> float:
    """Convert joules to foot-pounds."""
    return _unary(_ffi.lib.LobJToFtLbs, value)


def ft_lbs_to_j(value: float) -> float:
    """Convert foot-pounds to joules."""
    return _unary(_ffi.lib.LobFtLbsToJ, value)


def m_to_yd(value: float) -> float:
    """Convert meters to yards."""
    return _unary(_ffi.lib.LobMToYd, value)


def yd_to_ft(value: float) -> float:
    """Convert yards to feet."""
    return _unary(_ffi.lib.LobYdToFt, value)


def m_to_ft(value: float) -> float:
    """Convert meters to feet."""
    return _unary(_ffi.lib.LobMToFt, value)


def ft_to_in(value: float) -> float:
    """Convert feet to inches."""
    return _unary(_ffi.lib.LobFtToIn, value)


def mm_to_in(value: float) -> float:
    """Convert millimeters to inches."""
    return _unary(_ffi.lib.LobMmToIn, value)


def cm_to_in(value: float) -> float:
    """Convert centimeters to inches."""
    return _unary(_ffi.lib.LobCmToIn, value)


def yd_to_m(value: float) -> float:
    """Convert yards to meters."""
    return _unary(_ffi.lib.LobYdToM, value)


def ft_to_m(value: float) -> float:
    """Convert feet to meters."""
    return _unary(_ffi.lib.LobFtToM, value)


def ft_to_yd(value: float) -> float:
    """Convert feet to yards."""
    return _unary(_ffi.lib.LobFtToYd, value)


def in_to_mm(value: float) -> float:
    """Convert inches to millimeters."""
    return _unary(_ffi.lib.LobInToMm, value)


def in_to_cm(value: float) -> float:
    """Convert inches to centimeters."""
    return _unary(_ffi.lib.LobInToCm, value)


def in_to_ft(value: float) -> float:
    """Convert inches to feet."""
    return _unary(_ffi.lib.LobInToFt, value)


def pa_to_in_hg(value: float) -> float:
    """Convert pascals to inches of mercury."""
    return _unary(_ffi.lib.LobPaToInHg, value)


def mbar_to_in_hg(value: float) -> float:
    """Convert millibars to inches of mercury."""
    return _unary(_ffi.lib.LobMbarToInHg, value)


def psi_to_in_hg(value: float) -> float:
    """Convert pounds per square inch (PSI) to inches of mercury."""
    return _unary(_ffi.lib.LobPsiToInHg, value)


def lbs_to_grain(value: float) -> float:
    """Convert pounds to grains."""
    return _unary(_ffi.lib.LobLbsToGrain, value)


def g_to_grain(value: float) -> float:
    """Convert grams to grains."""
    return _unary(_ffi.lib.LobGToGrain, value)


def kg_to_grain(value: float) -> float:
    """Convert kilograms to grains."""
    return _unary(_ffi.lib.LobKgToGrain, value)


def kg_sq_m_to_pmsi(value: float) -> float:
    """Convert kilograms per square meter to pounds mass per square inch."""
    return _unary(_ffi.lib.LobKgSqMToPmsi, value)


def fps_to_mps(value: float) -> float:
    """Convert feet per second to meters per second."""
    return _unary(_ffi.lib.LobFpsToMps, value)


def mps_to_fps(value: float) -> float:
    """Convert meters per second to feet per second."""
    return _unary(_ffi.lib.LobMpsToFps, value)


def kph_to_mph(value: float) -> float:
    """Convert kilometers per hour to miles per hour."""
    return _unary(_ffi.lib.LobKphToMph, value)


def kn_to_mph(value: float) -> float:
    """Convert knots to miles per hour."""
    return _unary(_ffi.lib.LobKnToMph, value)


def ms_to_s(value: float) -> float:
    """Convert milliseconds to seconds."""
    return _unary(_ffi.lib.LobMsToS, value)


def us_to_s(value: float) -> float:
    """Convert microseconds to seconds."""
    return _unary(_ffi.lib.LobUsToS, value)


def s_to_ms(value: float) -> float:
    """Convert seconds to milliseconds."""
    return _unary(_ffi.lib.LobSToMs, value)


def s_to_us(value: float) -> float:
    """Convert seconds to microseconds."""
    return _unary(_ffi.lib.LobSToUs, value)


def deg_c_to_deg_f(value: float) -> float:
    """Convert degrees Celsius to degrees Fahrenheit."""
    return _unary(_ffi.lib.LobDegCToDegF, value)


# @}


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
