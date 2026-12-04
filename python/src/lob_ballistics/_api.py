# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""High-level Python bindings for the ``lob`` exterior ballistics library."""

from __future__ import annotations

from collections.abc import Iterable, Mapping
from dataclasses import dataclass
from enum import IntEnum
import math

from . import _ffi
from ._convert import finite_float

_UINT32_MAX = 0xFFFFFFFF


class DragFunction(IntEnum):
    """Standard drag functions accepted by ``Builder.bc_drag_function``."""

    G1 = 1
    G2 = 2
    G5 = 5
    G6 = 6
    G7 = 7
    G8 = 8


class Atmosphere(IntEnum):
    """Reference atmospheric models accepted by ``Builder.bc_atmosphere``."""

    ARMY_STANDARD_METRO = 0
    ICAO = 1


_ATMOSPHERE_ALIASES: dict[str, int] = {
    "ArmyStandardMetro": int(Atmosphere.ARMY_STANDARD_METRO),
    "ARMY_STANDARD_METRO": int(Atmosphere.ARMY_STANDARD_METRO),
    "ICAO": int(Atmosphere.ICAO),
}

_DRAG_FUNCTION_ALIASES: dict[str, int] = {}

_ERROR_NAMES: tuple[str, ...] = (
    "None",
    "AirPressureOOR",
    "AltitudeOfBarometerOOR",
    "AltitudeOfFiringSiteOOR",
    "AltitudeOfThermometerOOR",
    "AzimuthOOR",
    "BallisticCoefficientOOR",
    "BallisticCoefficientRequired",
    "BaseDiameterOOR",
    "BcBandsInvalid",
    "BcBandsNotMonotonic",
    "BcBandsTooShort",
    "DiameterOOR",
    "HumidityOOR",
    "InitialVelocityRequired",
    "InternalError",
    "LatitudeOOR",
    "LaunchAngleRequired",
    "LengthOOR",
    "MachDragTableInvalid",
    "MachDragTableNotMonotonic",
    "MachDragTableTooShort",
    "MassOOR",
    "MaximumTimeOOR",
    "MeplatDiameterOOR",
    "NoseLengthOOR",
    "NotFormed",
    "OgiveRtROOR",
    "RangeAngleOOR",
    "SplineCoefsInvalid",
    "TailLengthOOR",
    "WindHeadingOOR",
    "WindProfileInvalid",
    "WindProfileNotMonotonic",
    "WindProfileTooLong",
    "ZeroAngleOOR",
    "ZeroDistanceOOR",
    "ZeroUnreachable",
    "NumberOfErrors",
)


class LobError(Exception):
    """Error raised when the lob builder or solver rejects configuration."""

    def __init__(self, code: int) -> None:
        name = (
            _ERROR_NAMES[code]
            if 0 <= code < len(_ERROR_NAMES)
            else "UnknownError"
        )
        super().__init__(f"lob: {name} (code {code})")
        self.code: int = code


@dataclass(frozen=True, slots=True)
class ForwardRow:
    """Single row of a forward-trajectory firing solution."""

    range_ft: int
    range_yds: float
    velocity_fps: int
    energy_ft_lbs: int
    elevation_inch: float
    deflection_inch: float
    time_of_flight_sec: float


@dataclass(frozen=True, slots=True)
class InverseRow:
    """Single row of an inverse-trajectory firing solution."""

    range_ft: int
    range_yds: float
    velocity_fps: int
    energy_ft_lbs: int
    elevation_moa: float
    deflection_moa: float
    time_of_flight_sec: float


@dataclass(frozen=True, slots=True)
class WindPoint:
    """Downrange wind profile measurement point."""

    range_ft: float
    heading_deg: float
    speed_mph: float
    height_ft: float | None = None


def version() -> str:
    """Return the underlying ``lob`` library version string."""
    raw = _ffi.lib.LobVersion()
    if raw is None:
        raise RuntimeError("lob: LobVersion returned NULL")
    return bytes(raw).decode("utf-8")


def _strict_int(value: object, name: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise TypeError(f"lob: {name} must be an int")
    return int(value)


def _bounded_int(
    value: object, name: str, minimum: int, maximum: int
) -> int:
    integer = _strict_int(value, name)
    if integer < minimum or integer > maximum:
        raise ValueError(
            f"lob: {name} must be an integer in {minimum}..{maximum}"
        )
    return integer


def _uint16(value: object, name: str) -> int:
    return _bounded_int(value, name, 0, 0xFFFF)


def _clock_angle(value: object, name: str) -> int:
    return _bounded_int(value, name, 1, 12)


def _enum_value(
    value: object,
    enum_cls: type[IntEnum],
    aliases: Mapping[str, int],
    name: str,
) -> int:
    if isinstance(value, bool):
        raise TypeError(
            f"lob: {name} must be an int, {enum_cls.__name__}, or str"
        )
    if isinstance(value, str):
        if value in aliases:
            return int(aliases[value])
        if value in enum_cls.__members__:
            return int(enum_cls.__members__[value].value)
        raise ValueError(f"lob: invalid {name}: {value!r}")
    if isinstance(value, int):
        try:
            return int(enum_cls(value))
        except ValueError as exc:
            raise ValueError(f"lob: invalid {name}: {value!r}") from exc
    raise TypeError(
        f"lob: {name} must be an int, {enum_cls.__name__}, or str"
    )


def _iter_items(values: object, name: str) -> list[object]:
    if isinstance(values, (str, bytes, bytearray, Mapping)) or not isinstance(
        values, Iterable
    ):
        raise TypeError(f"lob: {name} must be a sequence or iterable")
    return list(values)


def _float_sequence(values: object, name: str) -> list[float]:
    return [
        finite_float(item, f"{name}[{index}]")
        for index, item in enumerate(_iter_items(values, name))
    ]


_WIND_POINT_REQUIRED_KEYS = frozenset({"range_ft", "heading_deg", "speed_mph"})
_WIND_POINT_KEYS = _WIND_POINT_REQUIRED_KEYS | {"height_ft"}


def _wind_points(points: object) -> list[tuple[float, float, float, float]]:
    result: list[tuple[float, float, float, float]] = []
    for index, item in enumerate(_iter_items(points, "points")):
        if isinstance(item, WindPoint):
            raw_range: object = item.range_ft
            raw_heading: object = item.heading_deg
            raw_speed: object = item.speed_mph
            raw_height: object = item.height_ft
        elif isinstance(item, Mapping):
            keys = set(item.keys())
            unknown = keys - _WIND_POINT_KEYS
            if unknown:
                bad_keys = ", ".join(sorted(map(repr, unknown)))
                raise ValueError(
                    f"lob: points[{index}] has unknown keys: {bad_keys}"
                )
            missing = _WIND_POINT_REQUIRED_KEYS - keys
            if missing:
                missing_keys = ", ".join(sorted(missing))
                raise ValueError(
                    f"lob: points[{index}] missing required keys: {missing_keys}"
                )
            raw_range = item["range_ft"]
            raw_heading = item["heading_deg"]
            raw_speed = item["speed_mph"]
            raw_height = item.get("height_ft")
        else:
            raise TypeError(
                f"lob: points[{index}] must be a WindPoint or mapping"
            )

        range_ft = finite_float(raw_range, f"points[{index}].range_ft")
        heading_deg = finite_float(raw_heading, f"points[{index}].heading_deg")
        speed_mph = finite_float(raw_speed, f"points[{index}].speed_mph")
        height_ft = (
            math.nan
            if raw_height is None
            else finite_float(raw_height, f"points[{index}].height_ft")
        )
        result.append((range_ft, heading_deg, speed_mph, height_ft))
    return result


def _ranges_to_feet(values: object, yards: bool) -> list[int]:
    feet: list[int] = []
    previous = -1
    for index, value in enumerate(_iter_items(values, "ranges")):
        label = f"ranges[{index}]"
        if yards:
            yards_val = finite_float(value, label)
            if yards_val < 0:
                raise ValueError(f"lob: {label} must be non-negative")
            scaled = yards_val * 3.0
            if not math.isfinite(scaled):
                raise ValueError(f"lob: {label} is out of range")
            range_ft = math.floor(scaled + 0.5)
        else:
            range_ft = _strict_int(value, label)
            if range_ft < 0:
                raise ValueError(f"lob: {label} must be non-negative")
        if range_ft > _UINT32_MAX:
            raise ValueError(f"lob: {label} is out of range")
        if range_ft <= previous:
            raise ValueError("lob: ranges must be strictly ascending")
        previous = range_ft
        feet.append(range_ft)
    return feet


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
