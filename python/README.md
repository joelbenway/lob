# lob-ballistics

[![PyPI](https://img.shields.io/pypi/v/lob-ballistics.svg)](https://pypi.org/project/lob-ballistics/) [![CI](https://github.com/joelbenway/lob/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/joelbenway/lob/actions/workflows/ci.yml) [![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://github.com/joelbenway/lob/blob/master/COPYING.md)

Exterior ballistics calculation library providing Python bindings for the GPL-3.0-or-later [`lob`](https://github.com/joelbenway/lob) C++ library.

> **Package identity:** Install this package as **`lob-ballistics`** (`import lob_ballistics`). It is unrelated to the `lob` package on PyPI.

## Installation

Requires Python 3.10 or newer:

```sh
pip install lob-ballistics
```

## Quick Start

Both `Builder` and `Context` are Python context managers—prefer `with` blocks over manual `close()` calls:

```python
from lob_ballistics import Builder, DragFunction

with (
    Builder()
    .ballistic_coefficient_psi(0.243)
    .bc_drag_function(DragFunction.G7)
    .diameter_inch(0.308)
    .mass_grains(168)
    .initial_velocity_fps(2700)
    .zero_distance_yds(100.0)
) as builder:
    with builder.build() as ctx:
        # Forward trajectory in yards (drop and deflection in inches)
        for row in ctx.solve_yds([0, 100, 200, 300]):
            print(
                f"{row.range_yds:.0f} yd: drop {row.elevation_inch:.2f} in, "
                f"vel {row.velocity_fps} fps"
            )

        # Inverse sight adjustments in yards (elevation and windage in MOA)
        for row in ctx.solve_inverse_yds([100, 200, 300]):
            print(f"{row.range_yds:.0f} yd: dial {row.elevation_moa:.2f} MOA up")
```

## Builder Reuse and Parameter Sweeps

`Builder` is explicitly reusable across multiple `build()` calls. Each `build()` returns an independent, immutable `Context` snapshot that is unaffected by later `Builder` mutations, `reset()`, or `close()`:

```python
from lob_ballistics import Builder, DragFunction

with (
    Builder()
    .ballistic_coefficient_psi(0.243)
    .bc_drag_function(DragFunction.G7)
    .diameter_inch(0.308)
    .mass_grains(168)
    .zero_distance_yds(100.0)
) as builder:
    for mv in (2650, 2700, 2750):
        with builder.initial_velocity_fps(mv).build() as ctx:
            row = ctx.solve_yds([500])[0]
            print(f"MV {mv}: drop {row.elevation_inch:.2f} in")
```

## Forward, Inverse, and ELR Solvers

`Context` provides eight solver methods covering distance units (`_ft` in whole feet, `_yds` in yards), solver direction, and atmospheric lapse modeling:

- **Forward solvers** (`solve_ft`, `solve_yds`): Return a `list[ForwardRow]` with `range_ft`, `range_yds`, `velocity_fps`, `energy_ft_lbs`, `elevation_inch`, `deflection_inch`, `time_of_flight_sec`, and `mach` (computed binding-side as `velocity_fps / context.speed_of_sound_fps`; core C/C++ users compute `velocity / LobContextSpeedOfSoundFps(&ctx)`).
- **Inverse solvers** (`solve_inverse_ft`, `solve_inverse_yds`): Return a `list[InverseRow]` with `elevation_moa` and `deflection_moa` sight dial adjustments computed by a closed-form geometric correction on top of the forward solution; `velocity_fps`, `energy_ft_lbs`, `time_of_flight_sec`, and `mach` come from that unadjusted forward shot.
- **Extended Long Range (ELR) solvers** (`solve_elr_ft`, `solve_elr_yds`, `solve_inverse_elr_ft`, `solve_inverse_elr_yds`): Continuously recalculate ambient air density, pressure, and speed of sound along the flight path as altitude changes; `solve_inverse_elr_*` solves each nonzero range with lapse-scaled atmosphere recalculation for all core output fields. Row `mach` in bindings uses firing-site `context.speed_of_sound_fps`.

Requested ranges must be non-negative and strictly ascending. If a projectile falls short or hits a configured minimum speed, minimum energy, or maximum time limit, the solvers return only the reached rows without raising an error.

`Context` also exposes read-only derived values from the build: `speed_of_sound_fps`, `air_density_lbs_per_cu_ft`, `gravity_fps_sq`, `zero_angle_moa`, `zero_azimuth_moa`, `stability_factor` (`NaN` if unset), `aerodynamic_jump_moa` (`0.0` if no crosswind/spin), and `spline_coefficients()` (owned `list[float]` of 60 pre-scaled spline floats with BC and atmosphere reference baked in, matching `Builder.spline_coefficients(...)`).

## Wind Configuration

For uniform wind, specify direction (the direction air blows *toward*) with `Builder.wind_heading_deg(...)` (degrees clockwise from line of fire: `0.0` = tailwind / `+X`, `90.0` = left-to-right / `+Z` shooter's right, `180.0` = headwind / `-X`, `270.0` = right-to-left / `-Z` shooter's left) or `Builder.wind_heading_clock(...)` (clock hours `1..12`: `12` = tailwind, `3` = left-to-right). For the direction air blows *from* (meteorological origin), use `Builder.wind_origin_deg(...)` or `Builder.wind_origin_clock(...)` (`0.0` / `12` = headwind / `-X`, `90.0` / `3` = right-to-left / `-Z`, last setter wins; finite degrees in `[-360, 360]`). Positive `deflection_inch` and positive `optic_lateral_offset_inches` both correspond to `+Z` (the shooter's right).

Model multi-point downrange wind with `Builder.wind_profile(...)` using `WindPoint` instances (`origin_deg` is the direction air blows *from*; use `Builder.wind_profile_heading(...)` to interpret `origin_deg` as heading *toward*) and optional power-law boundary layer shear via `Builder.wind_shear_exponent(...)`:

```python
from lob_ballistics import Builder, DragFunction, WindPoint

with (
    Builder()
    .ballistic_coefficient_psi(0.243)
    .bc_drag_function(DragFunction.G7)
    .initial_velocity_fps(2700)
    .zero_distance_yds(100.0)
    .wind_profile(
        [
            WindPoint(range_ft=0.0, origin_deg=90.0, speed_mph=8.0, height_ft=5.0),
            WindPoint(range_ft=1500.0, origin_deg=75.0, speed_mph=12.0),
        ]
    )
    .wind_shear_exponent(0.143)
) as builder:
    with builder.build() as ctx:
        rows = ctx.solve_yds([300, 600, 900])
```

## Unit Conversions

Native solver inputs and outputs use customary U.S. units, and the package exports conversion helpers backed by the C library:

```python
from lob_ballistics import (
    deg_c_to_deg_f,
    g_to_grain,
    m_to_yd,
    mbar_to_in_hg,
    mil_to_moa,
    moa_to_mil,
    mps_to_fps,
)

fps = mps_to_fps(820.0)
grains = g_to_grain(10.89)
mils = moa_to_mil(12.5)
```

## Resource Management

Prefer Python `with` blocks (`with Builder() as builder:` and `with builder.build() as ctx:`) to release underlying native buffers deterministically when exiting scope. Both classes also provide explicit `close()` (and `dispose()` alias) methods, `Builder` registers a `weakref.finalize` cleanup hook, and `Context` buffers are reclaimed on garbage collection.

## Documentation

Full class, method, and OKF conceptual documentation is available in the project's [Technical Reference](https://joelbenway.github.io/lob/docs/):

- [Python API Reference](https://joelbenway.github.io/lob/docs/group__api__python.html)
- [Builder Reference](https://joelbenway.github.io/lob/docs/classlob__ballistics_1_1__api_1_1Builder.html)
- [Context Reference](https://joelbenway.github.io/lob/docs/classlob__ballistics_1_1__api_1_1Context.html)
- [LobError Reference](https://joelbenway.github.io/lob/docs/classlob__ballistics_1_1__api_1_1LobError.html)

## License

`lob-ballistics` is offered under a dual-licensing model:

- **Open Source:** Licensed under the GNU General Public License v3 or later ([`COPYING.md`](https://github.com/joelbenway/lob/blob/master/COPYING.md)).
- **Commercial License:** Available from **4th Box LLC** for proprietary products or closed-source integrations—visit [joel.benway.me](https://joel.benway.me) for details.
