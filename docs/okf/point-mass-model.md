---
type: Concept
title: Point-Mass Model
description: The equations lob integrates, and why it steps by distance instead of time.
tags: [physics, equations-of-motion, integration]
generated: { by: human:joel, at: 2026-10-09T00:00:00Z }
verified: [{ by: human:joel, at: 2026-10-09T00:00:00Z }]
status: draft
---

# Point-Mass Model

lob models a projectile as a point mass with three degrees of freedom:
where it is, how fast it is moving, and how long it has been flying. No
body, no orientation, no spin axis in the state vector. That is a severe
simplification of a real bullet, and it is the right one. The
point-mass trajectory is what the published reference solutions solve,
so solving the same problem is what lets lob be checked against them.
The things a point mass cannot represent, chiefly lift and the
aerodynamics of a real body, enter later as measured corrections rather
than as something guessed at mid-trajectory.

## The state, and why distance is the independent variable

The state is a position, a velocity, and a time of flight. What makes
the model interesting is the choice of independent variable: lob steps
forward by down-range distance, not by time.

The reason is control. Stepping by distance means a single step
parameter, expressed in yards of down-range progress, directly
governs both accuracy and cost. A caller intercepting a target a few
hundred yards out and a caller solving a multi-mile shot want different
resolutions, and they get them from the same knob because the knob is
already in the units they care about. Integrating in time would put the
resolution choice in a place where the mapping from step size to
trajectory accuracy depends on the shot itself.

Time of flight rides along inside the integration as a third component
of the state, rather than being estimated afterward from the finished
trajectory. It falls out of the stepping for free that way, and it
stays consistent with the path that was actually taken rather than
being reconstructed from it.

## The equations

In the time domain, the model is the familiar one:

```text
dp/dt = v
dv/dt = -k * |v - w| * (v - w)  -  Coriolis(v)  +  g
d(TOF)/dt = 1
```

where `w` is the wind vector, `g` is gravity, and `k` collects the
Mach-dependent drag coefficient with the local air density. Drag acts
on the velocity _relative to the air_, not relative to the ground,
which is the entire reason wind enters the drag term and not as a
separate nudge. (The drag-curve Mach lookup uses airspeed `|v - w|`
divided by the local speed of sound.)

Because lob steps by down-range distance, everything divides through by
the down-range velocity component:

```text
dp/dx = v / vx
dv/dx = dv/dt / vx
```

and the time of flight, which accumulates in the time domain, becomes
the reciprocal of down-range speed per unit distance. One expression
covers all three state components, evaluated at whatever the current
down-range position is.

Gravity and the rotation of the Earth are handled as adjustments to
that frame rather than as separate physics. Gravity is rotated into the
trajectory's own axes by the range inclination, so a shot downhill and
the same shot uphill fall in the direction the shooter is actually
facing. When latitude and/or firing-site altitude are supplied, `g` is
computed from WGS 84 Somigliana normal gravity and Cassinis height
dependence (`source/calc.hpp`) rather than the constant standard value
`32.17405 ft/s^2`; fixed-density solvers hold that firing-site `g`
constant, while ELR (`DensityMode::kLapse`) solvers also evaluate the
exact quadratic Cassinis height scaling continuously in flight via
precomputed `gravity_c1` and `gravity_c2` multipliers on `p · g`. When
neither latitude nor altitude is supplied, `g` stays exactly
`32.17405 ft/s^2` with `gravity_c1 = gravity_c2 = 0.0`. The Coriolis term is the standard coupling of the three axes
for a rotating observer:

```text
dvx/dt -= vy * 2w cos(lat) sin(az) + vz * 2w sin(lat)
dvy/dt += vx * 2w cos(lat) sin(az) + vz * 2w cos(lat) cos(az)
dvz/dt += vx * 2w sin(lat)         - vy * 2w cos(lat) cos(az)
```

Only the latitude and azimuth of the shot are involved, and the
coefficients collapse to three scalars that get computed once when the
context is built rather than on every step.

## Frame and signs

`lob` coordinates are right-handed in the firing-site frame:

- **$+X$**: down-range along the horizontal bore azimuth
- **$+Y$**: vertical, positive up
- **$+Z$**: lateral horizontal, **positive to the shooter's right**

Wind heading is the **direction the wind blows toward** (not meteorological origin):

- $0^\circ$ / 12 o'clock: tailwind (blowing toward $+X$, downrange)
- $90^\circ$ / 3 o'clock: left-to-right crosswind (blowing toward $+Z$, shooter's right)
- $180^\circ$ / 6 o'clock: headwind (blowing toward $-X$, uprange)
- $270^\circ$ / 9 o'clock: right-to-left crosswind (blowing toward $-Z$, shooter's left)

Wind origin (`WindOrigin`, `WindOriginDeg`, and the default for `WindProfile` via `LobWindPoint::origin_deg`) is the **direction the wind blows from**:

- $0^\circ$ / 12 o'clock: headwind (blowing toward $-X$, uprange)
- $90^\circ$ / 3 o'clock: right-to-left crosswind (blowing toward $-Z$, shooter's left)
- $180^\circ$ / 6 o'clock: tailwind (blowing toward $+X$, downrange)
- $270^\circ$ / 9 o'clock: left-to-right crosswind (blowing toward $+Z$, shooter's right)

A $90^\circ$ / 3 o'clock heading ($270^\circ$ / 9 o'clock origin) crosswind pushes air toward $+Z$ (right), producing a positive aerodynamic drag acceleration $+a_z$ that displaces the bullet to the right ($+Z$). Right-hand spin drift and northern-hemisphere north-shot Coriolis likewise deflect toward $+Z$ (right).

Caller-facing conventions share this same frame:

- `OpticLateralOffsetInches`: positive places the optic to the **shooter's right** (`+Z`, stored as `+value / 12 ft` in `LobContext.optic_offset`).
- `ZeroAzimuthMOA`: positive aims the bore to the **shooter's right** (toward `+Z`, e.g., toward a right-offset optic).
- `deflection`: forward output is bullet position minus line-of-sight plane ($Z_{\text{bullet}} - Z_{\text{sight}}$), so positive deflection means the bullet is to the **shooter's right** of the reticle. Inverse output negates the miss, so positive MOA means **dial right**.

Where the ballistic coefficient is folded in depends on how the drag
curve was supplied. A standard curve carries it, scaled into the curve
itself, so the density scaling applied each step stays a pure
function of the air. A custom table or a velocity-band curve already
embeds it. Either way the per-step scaling only has to answer "how
thick is the air right here", which keeps the two concerns from
competing for the same coefficient.

## When the projectile stops advancing

A step-by-distance integrator has a degenerate case: if the projectile
is no longer making down-range progress, there is no distance left to
step through and dividing by its down-range velocity is undefined.
That happens when a lofted shot has passed its apex and is falling
nearly straight down.

When down-range velocity becomes nonpositive, `DsDxCore6` (wrapped by
`DsDxCore`) zeroes the derivative contribution and `TrajectoryStepper::Step`
holds velocity at zero; this prevents continued descent in the
distance-based integration rather than producing a division by zero. Both
solver families handle terminal and stalled states explicitly: the
angle-solving helper `FireStateToTarget` — behind `SolveAngle`,
`SolveAngleELR`, `SolveAngleAzimuth`, and `SolveZeroAngles` — checks for
nonpositive down-range speed, `max_time`, `minimum_speed`, and the
100,000-step cap before each step (using subdivided `StepToTarget`
recovery if a step stalls mid-step) and returns "no answer" (`NaN`).
Likewise, `SolveRanges` — behind `LobSolve` and `LobSolveELR` — checks
those thresholds plus steep drop (`|vy| > 3 * vx`) at launch before
stepping (including speed thresholds derived from `minimum_energy`),
emits the launch state only if range zero was not already recorded, and
places mid-step terminal rows via bisection on the cubic Hermite dense
output. It also enforces the 100,000-step cap and maintains the
invariant that speed starts strictly above `minimum_speed` so any
subsequent step that zeroes velocity terminates immediately on the
minimum-speed check.
Because `LobSolveInverse` and `LobSolveInverseELR` start from `LobSolve`
and truncate at the first row short of its requested range, all forward
and inverse paths terminate cleanly and agree when a shot cannot advance.

## Two step variants

The equations above admit two ways to treat the air, and lob ships both
because they trade against each other. Which one runs is an explicit
caller choice: the `Solve` family always uses one variant, the `SolveELR`
family always uses the other. There is no automatic switching mid-solve.

The **fast variant** assumes the air is the air at the firing site, for
the whole flight. A bullet that stays in roughly one atmosphere sees
almost no error from this, and the per-step cost drops to almost
nothing because nothing about the air needs recomputing. This is the
variant behind `Solve`, zero searches, and `SolveInverse`.

The **lapse variant** recomputes density and speed of sound each step,
projecting the projectile's climb onto the standard lapse rate, so a
long shot that gains thousands of feet of altitude flies through
correctly thinning air. It costs real work per step. This is the variant
behind `SolveELR` and `SolveInverseELR`.

`SolveInverse` never uses the lapse variant, no matter how far the shot
drops; `SolveInverseELR` always uses it, no matter how short the shot.
The two are not guaranteed to agree when altitude-dependent drag or
speed-of-sound corrections are nonzero, so the choice is about how hard
the shot is and the tradeoff being made, not a correctness difference
in all conditions. For world-record attempts and leave-nothing-on-the-table
solving, call the ELR operations explicitly.

## Assumptions

Stated plainly, because they bound what the solutions mean:

- **Point mass.** No lift. The spin-related effects that a point mass
  cannot represent are applied afterward as corrections: the
  aerodynamic jump enters the launch angle, and spin drift enters the
  lateral deflection.
- **Flat Earth** over the horizon a trajectory actually covers.
  Earth curvature is not modeled; when latitude or altitude is supplied,
  `g` uses WGS 84 Somigliana normal gravity and Cassinis height
  dependence (held constant in fixed-density solvers, scaled in flight
  in ELR solvers).
- **Stationary, horizontally planar wind field.** Wind can vary piecewise linearly along down-range stations (`WindProfile`) and scale vertically with height via a Hellmann power-law exponent (`WindShearExponent`, with `height above shot plane + 1 ft` reference offset clamped to `[1, 300]` ft — so e.g. 1 ft above the shot plane uses a 2-ft shear height), or be supplied as a uniform vector, rather than modeling unsteady turbulence.

## Related

- [Drag Model](drag-model.md): the curve that supplies the drag term, and
  how the ballistic coefficient is folded into it.
- [Adams-Bashforth Integration](adams-bashforth-integration.md): the method that advances this
  system along its trajectory.
- [Angle Solver Mechanics](angle-solver.md): fires candidate
  trajectories through this model and reads back the miss.
