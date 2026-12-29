# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""High-level Python bindings for the `lob` exterior ballistics library."""

from __future__ import annotations

from collections.abc import Callable, Iterable, Mapping
import ctypes
from dataclasses import dataclass
from enum import IntEnum
import math
from typing import Any, TypeVar
import weakref

from . import _ffi
from ._convert import finite_float

# @defgroup api_python Python API (lob-ballistics)
# @brief Typed, zero-dependency Python 3.10+ bindings over the C ABI with
# fluent Builder, Context context managers, dataclasses, and unit conversions.
# @see @ref okf_point_mass_model
# @see @ref okf_builder_pattern
# @see @ref okf_solver_context
# @{

# @cond INTERNAL
_UINT32_MAX = 0xFFFFFFFF
_SPLINE_COEF_COUNT = 60
_CONTEXT_TOKEN = object()

_RowT = TypeVar("_RowT", "ForwardRow", "InverseRow")
# @endcond


class DragFunction(IntEnum):
    """Standard drag functions accepted by `Builder.bc_drag_function`."""

    G1 = 1
    G2 = 2
    G5 = 5
    G6 = 6
    G7 = 7
    G8 = 8


class Atmosphere(IntEnum):
    """Reference atmospheric models accepted by `Builder.bc_atmosphere`."""

    ARMY_STANDARD_METRO = 0
    ICAO = 1


# @cond INTERNAL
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
# @endcond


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
    velocity_fps: float
    energy_ft_lbs: int
    elevation_inch: float
    deflection_inch: float
    time_of_flight_sec: float
    mach: float


@dataclass(frozen=True, slots=True)
class InverseRow:
    """Single row of an inverse-trajectory firing solution."""

    range_ft: int
    range_yds: float
    velocity_fps: float
    energy_ft_lbs: int
    elevation_moa: float
    deflection_moa: float
    time_of_flight_sec: float
    mach: float


@dataclass(frozen=True, slots=True)
class WindPoint:
    """Downrange wind profile measurement point.

    `origin_deg` is the direction air blows *from* in degrees (0 = headwind
    -X, 90 = right-to-left -Z, 180 = tailwind +X, 270 = left-to-right +Z) when
    passed to `Builder.wind_profile`, or direction *toward* when passed to
    `Builder.wind_profile_heading`.
    """

    range_ft: float
    origin_deg: float
    speed_mph: float
    height_ft: float | None = None


def version() -> str:
    """Return the underlying `lob` library version string."""
    raw = _ffi.lib.LobVersion()
    if raw is None:
        raise RuntimeError("lob: LobVersion returned NULL")
    return bytes(raw).decode("utf-8")


# @cond INTERNAL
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


_WIND_POINT_REQUIRED_KEYS = frozenset({"range_ft", "origin_deg", "speed_mph"})
_WIND_POINT_KEYS = _WIND_POINT_REQUIRED_KEYS | {"height_ft"}


def _wind_points(points: object) -> list[tuple[float, float, float, float]]:
    result: list[tuple[float, float, float, float]] = []
    for index, item in enumerate(_iter_items(points, "points")):
        if isinstance(item, WindPoint):
            raw_range: object = item.range_ft
            raw_heading: object = item.origin_deg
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
            raw_heading = item["origin_deg"]
            raw_speed = item["speed_mph"]
            raw_height = item.get("height_ft")
        else:
            raise TypeError(
                f"lob: points[{index}] must be a WindPoint or mapping"
            )

        range_ft = finite_float(raw_range, f"points[{index}].range_ft")
        origin_deg = finite_float(raw_heading, f"points[{index}].origin_deg")
        speed_mph = finite_float(raw_speed, f"points[{index}].speed_mph")
        height_ft = (
            math.nan
            if raw_height is None
            else finite_float(raw_height, f"points[{index}].height_ft")
        )
        result.append((range_ft, origin_deg, speed_mph, height_ft))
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


def _destroy_builder(buf: ctypes.Array[ctypes.c_uint64]) -> None:
    _ffi.lib.LobBuilderDestroy(buf)
# @endcond


class Builder:
    """Fluent builder for configuring exterior ballistics solver parameters.

    Prefer managing lifecycle with a ``with`` block (``with Builder() as b:``).
    A ``Builder`` may be mutated and reused across multiple ``build()`` calls
    (e.g., for parameter sweeps); each ``build()`` produces an independent,
    immutable ``Context`` snapshot unaffected by later changes, ``reset()``,
    or ``close()``.
    """

    def __init__(self) -> None:
        """Create a new builder initialized to default solver parameters."""
        size = int(_ffi.lib.LobBuilderSize())
        buf = _ffi.alloc_aligned_buffer(size)
        _ffi.lib.LobBuilderInit(buf)
        self._buf: ctypes.Array[ctypes.c_uint64] | None = buf
        self._drag_buffers: tuple[ctypes.Array[ctypes.c_float], ...] = ()
        self._wind_buffer: ctypes.Array[_ffi.LobWindPointStruct] | None = None
        self._finalizer = weakref.finalize(self, _destroy_builder, buf)

    # @cond INTERNAL
    def _require_buf(self) -> ctypes.Array[ctypes.c_uint64]:
        if self._buf is None:
            raise RuntimeError("lob: Builder has been closed")
        return self._buf

    def _set_float(
        self, c_fn: Callable[[Any, float], Any], value: float, name: str
    ) -> Builder:
        buf = self._require_buf()
        c_fn(buf, finite_float(value, name))
        return self

    def _set_uint16(
        self, c_fn: Callable[[Any, int], Any], value: int, name: str
    ) -> Builder:
        buf = self._require_buf()
        c_fn(buf, _uint16(value, name))
        return self

    def _set_float_pair_table(
        self,
        xs: Iterable[float],
        ys: Iterable[float],
        x_name: str,
        y_name: str,
        c_fn: Callable[[Any, Any, Any, int], Any],
    ) -> Builder:
        buf = self._require_buf()
        x_vals = _float_sequence(xs, x_name)
        y_vals = _float_sequence(ys, y_name)
        if len(x_vals) != len(y_vals):
            raise ValueError(
                f"lob: {x_name} and {y_name} must have the same length"
            )
        count = len(x_vals)
        c_xs = (ctypes.c_float * max(1, count))(*x_vals)
        c_ys = (ctypes.c_float * max(1, count))(*y_vals)
        self._drag_buffers = (c_xs, c_ys)
        c_fn(buf, c_xs, c_ys, count)
        return self
    # @endcond

    def ballistic_coefficient_psi(self, value: float) -> Builder:
        """Set the ballistic coefficient in lb/in^2."""
        return self._set_float(
            _ffi.lib.LobBuilderBallisticCoefficientPsi,
            value,
            "ballistic_coefficient_psi",
        )

    def bc_atmosphere(
        self, value: Atmosphere | int | str
    ) -> Builder:
        """Set the reference atmosphere associated with the ballistic coefficient."""
        buf = self._require_buf()
        code = _enum_value(
            value, Atmosphere, _ATMOSPHERE_ALIASES, "bc_atmosphere"
        )
        _ffi.lib.LobBuilderBCAtmosphere(buf, code)
        return self

    def bc_drag_function(
        self, value: DragFunction | int | str
    ) -> Builder:
        """Set the reference drag function for the ballistic coefficient."""
        buf = self._require_buf()
        code = _enum_value(
            value, DragFunction, _DRAG_FUNCTION_ALIASES, "bc_drag_function"
        )
        _ffi.lib.LobBuilderBCDragFunction(buf, code)
        return self

    def diameter_inch(self, value: float) -> Builder:
        """Set projectile diameter (caliber) in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderDiameterInch, value, "diameter_inch"
        )

    def meplat_diameter_inch(self, value: float) -> Builder:
        """Set projectile meplat diameter in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderMeplatDiameterInch, value, "meplat_diameter_inch"
        )

    def base_diameter_inch(self, value: float) -> Builder:
        """Set projectile base diameter in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderBaseDiameterInch, value, "base_diameter_inch"
        )

    def length_inch(self, value: float) -> Builder:
        """Set total projectile length in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderLengthInch, value, "length_inch"
        )

    def nose_length_inch(self, value: float) -> Builder:
        """Set projectile nose length in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderNoseLengthInch, value, "nose_length_inch"
        )

    def tail_length_inch(self, value: float) -> Builder:
        """Set projectile boat-tail length in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderTailLengthInch, value, "tail_length_inch"
        )

    def ogive_rt_r(self, value: float) -> Builder:
        """Set projectile ogive Rt/R ratio."""
        return self._set_float(
            _ffi.lib.LobBuilderOgiveRtR, value, "ogive_rt_r"
        )

    def mach_vs_drag_table(
        self, machs: Iterable[float], drags: Iterable[float]
    ) -> Builder:
        """Load a custom Mach vs drag coefficient table."""
        return self._set_float_pair_table(
            machs,
            drags,
            "machs",
            "drags",
            _ffi.lib.LobBuilderSplineFitTable,
        )

    def bc_velocity_bands(
        self, fps: Iterable[float], bcs: Iterable[float]
    ) -> Builder:
        """Load stepped ballistic coefficients across velocity thresholds (fps)."""
        return self._set_float_pair_table(
            fps,
            bcs,
            "fps",
            "bcs",
            _ffi.lib.LobBuilderBCVelocityBands,
        )

    def spline_coefficients(self, coefs: Iterable[float]) -> Builder:
        """Load 60 precomputed cubic Hermite spline drag coefficients."""
        buf = self._require_buf()
        vals = _float_sequence(coefs, "coefs")
        if len(vals) != _SPLINE_COEF_COUNT:
            raise ValueError(
                f"lob: coefs must have {_SPLINE_COEF_COUNT} entries"
            )
        c_coefs = (ctypes.c_float * _SPLINE_COEF_COUNT)(*vals)
        self._drag_buffers = (c_coefs,)
        _ffi.lib.LobBuilderSplineCoefficients(buf, c_coefs)
        return self

    def mass_grains(self, value: float) -> Builder:
        """Set projectile mass in grains."""
        return self._set_float(
            _ffi.lib.LobBuilderMassGrains, value, "mass_grains"
        )

    def initial_velocity_fps(self, value: float) -> Builder:
        """Set projectile muzzle velocity in feet per second."""
        return self._set_float(
            _ffi.lib.LobBuilderInitialVelocityFps, value, "initial_velocity_fps"
        )

    def optic_height_inches(self, value: float) -> Builder:
        """Set sight height above bore centerline in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderOpticHeightInches, value, "optic_height_inches"
        )

    def optic_lateral_offset_inches(self, value: float) -> Builder:
        """Set sight lateral offset from bore centerline in inches (+ = right, +Z)."""
        return self._set_float(
            _ffi.lib.LobBuilderOpticLateralOffsetInches,
            value,
            "optic_lateral_offset_inches",
        )

    def twist_inches_per_turn(self, value: float) -> Builder:
        """Set barrel rifling twist rate in inches per turn."""
        return self._set_float(
            _ffi.lib.LobBuilderTwistInchesPerTurn,
            value,
            "twist_inches_per_turn",
        )

    def zero_angle_moa(self, value: float) -> Builder:
        """Set bore elevation angle relative to sight line in MOA."""
        return self._set_float(
            _ffi.lib.LobBuilderZeroAngleMOA, value, "zero_angle_moa"
        )

    def zero_azimuth_moa(self, value: float) -> Builder:
        """Set bore azimuth angle relative to sight line in MOA.

        Positive aims right (+Z).
        """
        return self._set_float(
            _ffi.lib.LobBuilderZeroAzimuthMOA, value, "zero_azimuth_moa"
        )

    def zero_distance_yds(self, value: float) -> Builder:
        """Set zero distance in yards."""
        return self._set_float(
            _ffi.lib.LobBuilderZeroDistanceYds, value, "zero_distance_yds"
        )

    def zero_impact_height_inches(self, value: float) -> Builder:
        """Set vertical impact offset at zero distance in inches."""
        return self._set_float(
            _ffi.lib.LobBuilderZeroImpactHeightInches,
            value,
            "zero_impact_height_inches",
        )

    def altitude_of_firing_site_ft(self, value: float) -> Builder:
        """Set firing site altitude above sea level in feet."""
        return self._set_float(
            _ffi.lib.LobBuilderAltitudeOfFiringSiteFt,
            value,
            "altitude_of_firing_site_ft",
        )

    def air_pressure_in_hg(self, value: float) -> Builder:
        """Set barometric air pressure in inches of mercury (inHg)."""
        return self._set_float(
            _ffi.lib.LobBuilderAirPressureInHg, value, "air_pressure_in_hg"
        )

    def altitude_of_barometer_ft(self, value: float) -> Builder:
        """Set barometer station altitude in feet."""
        return self._set_float(
            _ffi.lib.LobBuilderAltitudeOfBarometerFt,
            value,
            "altitude_of_barometer_ft",
        )

    def temperature_deg_f(self, value: float) -> Builder:
        """Set ambient air temperature in degrees Fahrenheit."""
        return self._set_float(
            _ffi.lib.LobBuilderTemperatureDegF, value, "temperature_deg_f"
        )

    def altitude_of_thermometer_ft(self, value: float) -> Builder:
        """Set thermometer station altitude in feet."""
        return self._set_float(
            _ffi.lib.LobBuilderAltitudeOfThermometerFt,
            value,
            "altitude_of_thermometer_ft",
        )

    def relative_humidity_percent(self, value: float) -> Builder:
        """Set ambient relative humidity in percent."""
        return self._set_float(
            _ffi.lib.LobBuilderRelativeHumidityPercent,
            value,
            "relative_humidity_percent",
        )

    def wind_heading_clock(self, value: int) -> Builder:
        """Set wind heading (direction air blows toward) as clock hour 1..12.

        12 is tailwind (+X), 3 is left-to-right (toward shooter's right, +Z),
        6 is headwind (-X), and 9 is right-to-left (toward shooter's left, -Z).
        """
        buf = self._require_buf()
        angle = _clock_angle(value, "wind_heading_clock")
        _ffi.lib.LobBuilderWindHeading(buf, angle)
        return self

    def wind_heading_deg(self, value: float) -> Builder:
        """Set wind heading (direction air blows toward) clockwise in degrees.

        0 is tailwind (+X), 90 is left-to-right (toward shooter's right, +Z),
        180 is headwind (-X), and 270 is right-to-left (toward shooter's left, -Z).
        """
        return self._set_float(
            _ffi.lib.LobBuilderWindHeadingDeg, value, "wind_heading_deg"
        )

    def wind_origin_clock(self, value: int) -> Builder:
        """Set wind origin (direction air blows from) as clock hour 1..12.

        12 is headwind (-X), 3 is right-to-left (-Z), 6 is tailwind (+X), and
        9 is left-to-right (+Z). Last setter wins against wind_heading_*.
        """
        buf = self._require_buf()
        angle = _clock_angle(value, "wind_origin_clock")
        _ffi.lib.LobBuilderWindOrigin(buf, angle)
        return self

    def wind_origin_deg(self, value: float) -> Builder:
        """Set wind origin (direction air blows from) clockwise in degrees.

        0 is headwind (-X), 90 is right-to-left (-Z), 180 is tailwind (+X), and
        270 is left-to-right (+Z). Last setter wins against wind_heading_*.
        """
        return self._set_float(
            _ffi.lib.LobBuilderWindOriginDeg, value, "wind_origin_deg"
        )

    def wind_speed_fps(self, value: float) -> Builder:
        """Set wind speed in feet per second."""
        return self._set_float(
            _ffi.lib.LobBuilderWindSpeedFps, value, "wind_speed_fps"
        )

    def wind_speed_mph(self, value: float) -> Builder:
        """Set wind speed in miles per hour."""
        return self._set_float(
            _ffi.lib.LobBuilderWindSpeedMph, value, "wind_speed_mph"
        )

    def wind_profile(
        self, points: Iterable[WindPoint | Mapping[str, float | None]]
    ) -> Builder:
        """Configure a downrange piecewise wind profile (origin_deg = from)."""
        buf = self._require_buf()
        rows = _wind_points(points)
        count = len(rows)
        c_points = (_ffi.LobWindPointStruct * max(1, count))(
            *(_ffi.LobWindPointStruct(*row) for row in rows)
        )
        self._wind_buffer = c_points
        _ffi.lib.LobBuilderWindProfile(buf, c_points, count)
        return self

    def wind_profile_heading(
        self, points: Iterable[WindPoint | Mapping[str, float | None]]
    ) -> Builder:
        """Configure a downrange wind profile with origin_deg as wind heading."""
        buf = self._require_buf()
        rows = _wind_points(points)
        count = len(rows)
        c_points = (_ffi.LobWindPointStruct * max(1, count))(
            *(_ffi.LobWindPointStruct(*row) for row in rows)
        )
        self._wind_buffer = c_points
        _ffi.lib.LobBuilderWindProfileHeading(buf, c_points, count)
        return self

    def wind_shear_exponent(self, value: float) -> Builder:
        """Set Hellmann wind shear power-law exponent."""
        return self._set_float(
            _ffi.lib.LobBuilderWindShearExponent, value, "wind_shear_exponent"
        )

    def azimuth_deg(self, value: float) -> Builder:
        """Set firing azimuth in degrees clockwise from True North."""
        return self._set_float(
            _ffi.lib.LobBuilderAzimuthDeg, value, "azimuth_deg"
        )

    def latitude_deg(self, value: float) -> Builder:
        """Set firing site latitude in degrees."""
        return self._set_float(
            _ffi.lib.LobBuilderLatitudeDeg, value, "latitude_deg"
        )

    def range_angle_deg(self, value: float) -> Builder:
        """Set target inclination angle in degrees."""
        return self._set_float(
            _ffi.lib.LobBuilderRangeAngleDeg, value, "range_angle_deg"
        )

    def minimum_speed(self, value: int) -> Builder:
        """Set solver minimum velocity cutoff in feet per second."""
        return self._set_uint16(
            _ffi.lib.LobBuilderMinimumSpeed, value, "minimum_speed"
        )

    def minimum_energy(self, value: int) -> Builder:
        """Set solver minimum energy cutoff in foot-pounds."""
        return self._set_uint16(
            _ffi.lib.LobBuilderMinimumEnergy, value, "minimum_energy"
        )

    def maximum_time(self, value: float) -> Builder:
        """Set solver maximum time of flight in seconds."""
        return self._set_float(
            _ffi.lib.LobBuilderMaximumTime, value, "maximum_time"
        )

    def step_size(self, value: int) -> Builder:
        """Set numerical solver spatial step size in inches (0 = default)."""
        return self._set_uint16(_ffi.lib.LobBuilderStepSize, value, "step_size")

    def reset(self) -> Builder:
        """Reset all builder options to defaults and release retained arrays."""
        buf = self._require_buf()
        _ffi.lib.LobBuilderReset(buf)
        self._drag_buffers = ()
        self._wind_buffer = None
        return self

    def build(self) -> Context:
        """Validate configuration and build an immutable ``Context`` snapshot.

        Subsequent mutations, ``reset()``, or ``close()`` on this ``Builder``
        do not affect previously built contexts. Prefer ``with builder.build()
        as ctx:`` to release context buffers deterministically.
        """
        buf = self._require_buf()
        ctx_buf = _ffi.alloc_aligned_buffer(int(_ffi.lib.LobContextSize()))
        _ffi.lib.LobBuilderBuild(buf, ctx_buf)
        err = int(_ffi.lib.LobContextError(ctx_buf))
        if err != 0:
            raise LobError(err)
        return Context(ctx_buf, _CONTEXT_TOKEN)

    def close(self) -> None:
        """Release the underlying C builder and retained array buffers."""
        buf = self._buf
        if buf is None:
            return
        self._finalizer.detach()
        self._buf = None
        try:
            _ffi.lib.LobBuilderDestroy(buf)
        finally:
            self._drag_buffers = ()
            self._wind_buffer = None

    def dispose(self) -> None:
        """Alias for `close()`."""
        self.close()

    def __enter__(self) -> Builder:
        """Enter the context manager and return this builder."""
        self._require_buf()
        return self

    def __exit__(
        self, exc_type: object, exc_val: object, exc_tb: object
    ) -> None:
        """Close the builder on context manager exit."""
        self.close()


class Context:
    """Immutable ballistic solver snapshot produced by ``Builder.build``.

    Supports the Python context-manager protocol (``with builder.build() as
    ctx:``). Built contexts share no mutable state with the originating
    ``Builder`` and remain valid after the builder is mutated, reset, or
    closed.
    """

    # @cond INTERNAL
    def __init__(
        self, buf: ctypes.Array[ctypes.c_uint64], token: object
    ) -> None:
        if token is not _CONTEXT_TOKEN:
            raise TypeError("lob: Context must be created by Builder.build")
        self._buf: ctypes.Array[ctypes.c_uint64] | None = buf

    def _require_buf(self) -> ctypes.Array[ctypes.c_uint64]:
        if self._buf is None:
            raise RuntimeError("lob: Context has been closed")
        return self._buf

    def _run(
        self,
        ranges: Iterable[int] | Iterable[float],
        *,
        yards: bool,
        solver_fn: Callable[[Any, Any, Any, int], int],
        row_factory: Callable[
            [int, float, float, int, float, float, float, float], _RowT
        ],
    ) -> list[_RowT]:
        buf = self._require_buf()
        feet = _ranges_to_feet(ranges, yards=yards)
        count = len(feet)
        if count == 0:
            return []
        c_ranges = (ctypes.c_uint32 * count)(*feet)
        c_outs = (_ffi.LobOutputStruct * count)()
        solved = int(solver_fn(buf, c_ranges, c_outs, count))
        ft_to_yd = _ffi.lib.LobFtToYd
        sos_fps = float(_ffi.lib.LobContextSpeedOfSoundFps(buf))
        rows: list[_RowT] = []
        for idx in range(solved):
            out = c_outs[idx]
            velocity_fps = float(out.velocity)
            rows.append(
                row_factory(
                    int(out.range),
                    float(ft_to_yd(float(out.range))),
                    velocity_fps,
                    int(out.energy),
                    float(out.elevation),
                    float(out.deflection),
                    float(out.time_of_flight),
                    velocity_fps / sos_fps,
                )
            )
        return rows
    # @endcond

    def solve_ft(self, ranges_ft: Iterable[int]) -> list[ForwardRow]:
        """Solve forward trajectory at downrange distances in whole feet."""
        return self._run(
            ranges_ft,
            yards=False,
            solver_fn=_ffi.lib.LobSolve,
            row_factory=ForwardRow,
        )

    def solve_yds(self, ranges_yd: Iterable[float]) -> list[ForwardRow]:
        """Solve forward trajectory at downrange distances in yards."""
        return self._run(
            ranges_yd,
            yards=True,
            solver_fn=_ffi.lib.LobSolve,
            row_factory=ForwardRow,
        )

    def solve_elr_ft(self, ranges_ft: Iterable[int]) -> list[ForwardRow]:
        """Solve ELR forward trajectory with lapse-scaled air in whole feet."""
        return self._run(
            ranges_ft,
            yards=False,
            solver_fn=_ffi.lib.LobSolveELR,
            row_factory=ForwardRow,
        )

    def solve_elr_yds(self, ranges_yd: Iterable[float]) -> list[ForwardRow]:
        """Solve ELR forward trajectory with lapse-scaled air in yards."""
        return self._run(
            ranges_yd,
            yards=True,
            solver_fn=_ffi.lib.LobSolveELR,
            row_factory=ForwardRow,
        )

    def solve_inverse_ft(self, ranges_ft: Iterable[int]) -> list[InverseRow]:
        """Solve inverse trajectory (MOA adjustments) in whole feet."""
        return self._run(
            ranges_ft,
            yards=False,
            solver_fn=_ffi.lib.LobSolveInverse,
            row_factory=InverseRow,
        )

    def solve_inverse_yds(self, ranges_yd: Iterable[float]) -> list[InverseRow]:
        """Solve inverse trajectory (MOA adjustments) in yards."""
        return self._run(
            ranges_yd,
            yards=True,
            solver_fn=_ffi.lib.LobSolveInverse,
            row_factory=InverseRow,
        )

    def solve_inverse_elr_ft(
        self, ranges_ft: Iterable[int]
    ) -> list[InverseRow]:
        """Solve ELR inverse trajectory (MOA adjustments) in whole feet."""
        return self._run(
            ranges_ft,
            yards=False,
            solver_fn=_ffi.lib.LobSolveInverseELR,
            row_factory=InverseRow,
        )

    def solve_inverse_elr_yds(
        self, ranges_yd: Iterable[float]
    ) -> list[InverseRow]:
        """Solve ELR inverse trajectory (MOA adjustments) in yards."""
        return self._run(
            ranges_yd,
            yards=True,
            solver_fn=_ffi.lib.LobSolveInverseELR,
            row_factory=InverseRow,
        )

    @property
    def speed_of_sound_fps(self) -> float:
        """Return firing-site speed of sound in fps stored in this context."""
        return float(_ffi.lib.LobContextSpeedOfSoundFps(self._require_buf()))

    @property
    def air_density_lbs_per_cu_ft(self) -> float:
        """Return firing-site air density in lb/ft^3 derived from this context."""
        return float(
            _ffi.lib.LobContextAirDensityLbsPerCuFt(self._require_buf())
        )

    @property
    def gravity_fps_sq(self) -> float:
        """Return firing-site gravity magnitude in ft/s^2 stored in this context."""
        return float(_ffi.lib.LobContextGravityFpsSq(self._require_buf()))

    @property
    def zero_angle_moa(self) -> float:
        """Return computed bore elevation zero angle in MOA."""
        return float(_ffi.lib.LobContextZeroAngleMoa(self._require_buf()))

    @property
    def zero_azimuth_moa(self) -> float:
        """Return computed bore azimuth zero angle in MOA."""
        return float(_ffi.lib.LobContextZeroAzimuthMoa(self._require_buf()))

    @property
    def stability_factor(self) -> float:
        """Return Miller/Boatright stability factor (Sg), or NaN if unset."""
        return float(_ffi.lib.LobContextStabilityFactor(self._require_buf()))

    @property
    def aerodynamic_jump_moa(self) -> float:
        """Return Litz aerodynamic jump in MOA (0.0 if no crosswind/spin)."""
        return float(_ffi.lib.LobContextAerodynamicJumpMoa(self._require_buf()))

    def spline_coefficients(self) -> list[float]:
        """Return an owned copy of the 60 pre-scaled drag spline coefficients.

        BC and atmosphere reference are baked in; pair with
        ``Builder.spline_coefficients`` to cache curves across rebuilds. For
        FPS-based BC velocity bands, firing-site speed of sound is also baked
        into the FPS-to-Mach mapping, so cached coefficients are only valid at
        the same speed of sound (otherwise refit the original FPS bands).
        """
        buf = self._require_buf()
        count = 60
        out = (ctypes.c_float * count)()
        copied = int(_ffi.lib.LobContextSplineCoefficients(buf, out, count))
        if copied != count:
            raise RuntimeError("lob: failed to read spline coefficients")
        return [float(v) for v in out]

    def close(self) -> None:
        """Release the underlying context buffer."""
        self._buf = None

    def dispose(self) -> None:
        """Alias for `close()`."""
        self.close()

    def __enter__(self) -> Context:
        """Enter the context manager and return this context."""
        self._require_buf()
        return self

    def __exit__(
        self, exc_type: object, exc_val: object, exc_tb: object
    ) -> None:
        """Close the context on context manager exit."""
        self.close()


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
