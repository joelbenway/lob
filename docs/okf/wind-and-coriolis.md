---
type: Concept
title: Wind and Coriolis
description: The two corrections that act on velocity rather than on geometry.
tags: [wind, coriolis, crosswind, shear]
generated: { by: human:joel, at: 2026-10-09T00:00:00Z }
verified: [{ by: human:joel, at: 2026-10-09T00:00:00Z }]
status: stable
---

# Wind and Coriolis

Wind and the Earth's rotation are the two corrections lob applies that
act on the projectile's velocity rather than on the geometry of its
path. Neither one changes the drag curve or the atmosphere. Both are
resolved once when the solver context is built and then applied at every
integration step, which is why they are cheap and why they are grouped
together here.

## Wind

Wind enters the equations in only two places, and understanding both of
them explains most of what wind does to a solution.

**Drag acts on airspeed, not groundspeed.** The trajectory computes its
drag from the projectile's velocity relative to the moving air. That
single fact accounts for the entire effect of a headwind or tailwind: a
headwind increases the relative speed the bullet sees and therefore the
drag it suffers, and a tailwind decreases both. Neither is a force
pushed on the bullet; both fall out of computing drag against the air
rather than the ground.

**Crosswind affects drag through relative airspeed, and spin adds jump.**
Lateral wind affects the trajectory through relative-air drag even
without spin corrections (drag acts on velocity relative to the moving
air). Spin effects add aerodynamic jump pitched at the muzzle, which is
covered in [Spin Drift and Aerodynamic Jump](spin-drift-and-aerodynamic-jump.md).
That correction reads only the lateral component of the wind at the muzzle,
and deliberately so: the lateral direction is perpendicular to the plane of
fire, so tilting the shot for an inclined range does not disturb it.

The heading convention specifies the **direction the wind blows toward**
(not meteorological origin) using a clock face or degrees clockwise from
the line of fire. Twelve o'clock (0°) is a tailwind (blowing downrange,
$+X$), three o'clock (90°) is a left-to-right crosswind (blowing toward
the shooter's right, $+Z$), six o'clock (180°) is a headwind (blowing
uprange, $-X$), and nine o'clock (270°) is a right-to-left crosswind
(blowing toward the shooter's left, $-Z$).

If you prefer the meteorological/shooting **origin** convention (the
direction air blows _from_), use `WindOrigin`, `WindOriginDeg`, or
`WindProfile` (`LobBuilderWindOrigin`, `LobBuilderWindOriginDeg`,
`LobBuilderWindProfile`, using `LobWindPoint::origin_deg`). Twelve
o'clock (`0°`) origin is a headwind ($-X$), three o'clock (`90°`) is
right-to-left ($-Z$), six o'clock (`180°`) is a tailwind ($+X$), and
nine o'clock (`270°`) is left-to-right ($+Z$). Origin setters convert internally to
heading (adding `180°`) with last-setter-wins semantics against
`WindHeading*` and `WindProfile`. Both `WindHeadingDeg` and
`WindOriginDeg` accept finite angles in `[-360, 360]°` (narrowed in
`0.18.0`; angles like `450°` now error). In `0.18.0`, positional wind
profile shapes that still compile or parse unchanged (C/C++ aggregate
`LobWindPoint{r, deg, spd}`, Python `WindPoint(0, 90, 10)`, `lobber`
positional JSON arrays and text lines, and `loblab` profile text) now
interpret the angle as **origin** rather than heading — a silent 180°
reversal unless migrated with `(heading + 180°) mod 360°` (for example,
`0,270,10` becomes `0,90,10`).

## Wind profiles

A single wind vector is the common case and is the default, but wind
does not hold still over a long trajectory, and lob can represent that.

A **profile** is a list of wind points along the trajectory, each with a
magnitude, an origin angle (`origin_deg`, direction the wind blows
_from_), and the height at which it was measured. A
weather reading taken at ground level does not describe the air a
long-range shot crosses at altitude, so each point's height matters.

Heights are normalized once, when the context is built, against a fixed
1-ft reference height using the power-law relation for wind speed versus
height with the caller-supplied shear exponent (defaulting to `0`, which
disables height scaling exactly). Building the profile up front means the
per-step query stays a simple interpolation rather than a `pow` call.

At solve time the profile does two things. It interpolates between the
points by down-range position, so a wind that changes along the shot
changes where the bullet is. And, when a nonzero shear exponent is set,
it scales with height above the shot plane plus the 1-ft reference
offset (clamped to `[1, 300]` ft, so e.g. 1 ft above the shot plane
uses a 2-ft shear height) using octave-reduced cubic Hermite
interpolation, modeling wind increasing with height. The exponent
defaults to no shear, so a caller who supplies a profile and nothing
else gets a wind that varies by range only; shear is something you opt
into.

Inclined fire has one subtlety. Height is measured against the plane
containing the trajectory, not against flat ground, so a downhill shot
is not quietly reading a different part of the wind profile than an
uphill one.

A profile with a single point is exactly equivalent to supplying a
uniform wind, down to the last bit, so the simple case is a genuine
special case of the general one and not a separate code path with its
own rounding.

## Coriolis

The Earth's rotation deflects a moving body. Over the length of a
trajectory the deflection is tiny, but it is systematic: a long shot
aimed north drifts consistently in one direction, and lob accounts for
it.

The correction is standard, derived from working in a rotating
reference frame. What lob does with it is unremarkable and
deliberately so. The shooter's latitude and azimuth determine three
scalars that couple the three velocity components to one another. Those
scalars are computed once when the context is built, and each step
adds the corresponding acceleration to the velocity, after drag and
before gravity.

The correction requires both a latitude and an azimuth. Supplying only
one is not an error, it simply produces no correction, because the
effect is a function of the pair. A shooter in Wisconsin who gives no
azimuth gets no Coriolis, which is the correct answer to the question
they did not ask.

lob does not model the related effect of a plumb line tilting away from
true vertical with down-range distance (Earth curvature). Only the three
Coriolis cross-product terms in the firing-site frame are applied.

## Limitations

- There is no vertical wind input. Updrafts and downdrafts are not
  represented; wind is horizontal.
- Altitude and range variation in wind are opt-in. Supplying a profile
  gets you variation by range, and supplying a shear exponent gets you
  variation by altitude, but neither is inferred.
- Crosswind affects relative-air drag regardless of spin corrections.
  A caller who omits the geometry the spin models need gets no
  aerodynamic jump from a crosswind, even though the lateral wind still
  acts through drag.

## Related

- [Point-Mass Model](point-mass-model.md): the trajectory these accelerations
  are applied to.
- [Spin Drift and Aerodynamic Jump](spin-drift-and-aerodynamic-jump.md): where the lateral wind
  component is consumed.
- [Atmospheric Model](atmospheric-model.md): the wind profile's altitude
  scaling is a separate matter from the air's density.
