---
type: DesignDecision
title: Angle Solver Mechanics
description: How the shared angle solver finds a launch angle, and what backs it.
tags: [numerics, solver]
generated: {by: human:joel, at: 2026-10-09T00:00:00Z}
verified: [{by: human:joel, at: 2026-10-09T00:00:00Z}]
status: draft
---

# Angle Solver Mechanics

lob has exactly one implementation that answers "what launch angle makes this
shot go there?". It serves both features that need that answer, through
two density entry points — `SolveAngle` for firing-site air, `SolveAngleELR`
for lapse-scaled air — but it is the same search down to the tolerance, the bounds, and
the iteration policy. This page explains the problem it solves, how it
works, why it is shared rather than duplicated, and what backs it up.

## The problem

Two features need a launch angle solved for:

- **Zero.** The shooter picks a distance and an impact height. lob
  returns the mechanical launch angle that puts the bullet through the
  optic axis at that distance. This is computed once, when the solver
  context is built, and stored as the context's zero angle.
- **Inverse.** The shooter asks for the adjustment that moves impact
  onto a target at some range. lob returns that adjustment *relative to
  the zero angle*, because that is what a shooter actually needs: the
  dope for the gun they just zeroed.

Both reduce to the same residual function. Fire a trajectory from a
candidate angle, integrate it out to the requested range, and measure
the miss:

```text
f(θ) = height_at_range(θ) - optic_height - desired_impact_height
```

The answer is the root of `f`. A zero is the root that lands on the
optic axis; an inverse adjustment is the root that lands on the
target, minus the zero.

Historically a ballistics library grows two implementations here, one
per call site, and the two drift subtly apart. That drift is the whole
reason this is one routine: a rifle zeroed by one solver and adjusted by
the other wears the difference between them as a bias.

## The zero angle is a number, not a procedure

The zero comes out of this solver when the caller does not supply one, and
is stored on the context as a single angle in minutes of arc. If the caller
already knows the zero, the build bounds-checks it and returns, skipping
the search entirely. That is the shape the whole design wants, and it is
worth being explicit about why.

A zero describes a gun, not a shot. Once you know the distance and the
impact height, the mechanical angle that sends the bullet through the
optic axis is a fixed property of the rifle, the ammunition, and the
conditions. Nothing about a later forward solve or inverse solve changes
it. So the search runs once, when the context is built, and what stays
behind is the answer rather than the machinery that found it.

Everything downstream then reads that number. A forward solve launches
from it. An inverse solve reports adjustments relative to it. The angle
solver uses it as the seed for every range in a table. None of them pays
for the search again, which is why a context that has been built is
cheap to keep solving against for as long as the caller likes.

The number is also portable in the useful sense. It is an angle, so it
does not care what units the shooter entered them in, and it does not
depend on the range being asked about. A caller who zeroed in SI units,
who queries in yards, and who hands the context to a colleague solving
in meters is passing around one number that means the same thing to all
of them.

There is a second saving available. A caller who already knows their
zero, from a dope book or a previous session, can state it directly. The
build then bounds-checks it and returns, skipping the seed and the
search altogether. For a shooter working from published data that is the
normal path, and it makes the zero a pure input rather than a
computation.

## How it works

The solver alternates between two cheap steps until it settles.

**Fire and measure.** Integrate a full trajectory from the candidate
angle out to the range, and return the residual `f`. The
[Adams-Bashforth](adams-bashforth-integration.md) integrator supplies the step, against the
[drag curve](drag-model.md) the context already carries.

**Geometric first step, then safeguarded Secant.** On the first iteration,
correct the angle in closed form. If the shot at range `R` landed `f` too low,
raise elevation by approximately `atan(f / R)`:

```text
θ_next = atan( tan(θ) - f / R )
```

This flat-fire correction already accounts for most of the error, so a good
seed often settles on that first pass. On subsequent iterations, two evaluated
points `(θ_prev, f_prev)` and `(θ, f)` are available, so the solver takes a
Secant step using the measured trajectory sensitivity `s = (f - f_prev) / (θ - θ_prev)`:

```text
θ_next = θ - f / s
```

Because `s` captures the actual drag, arc-length, and lapse-rate coupling at
range rather than the frozen vacuum derivative `R sec²(θ)`, convergence
upgrades from linear to superlinear (`p ≈ 1.618`). Whenever the measured slope
is degenerate, falls outside `[0.25, 4.0]` of `R sec²(θ)`, or would step
outside the launch-angle bounds, the update falls back to the closed-form
geometric step.

**Settle or give up.** Repeat until the angle stops moving by more than
the tolerance, then return. If a secant trial hits a terminal/non-finite
residual, the solver disables secant and retries with the closed-form
geometric step on the next iteration if one remains (if the failed
secant trial used the last permitted iteration, it returns `NaN` without
retrying). The search is bounded to a physically sensible range of
launch angles (`±45°`), and the iteration count is capped (`10` for 1D,
`12` for 2D), so the routine always terminates.

**Honest failure.** A shot that cannot reach the requested range at
all (it stalls out, or runs past its time or speed limits) has no
residual to speak of, and neither does a root outside the bounds. In
both cases the solver returns "no answer" rather than a plausible-looking
garbage angle. At build time that becomes an explicit unreachable-zero
error; in an inverse solve it truncates the batch at the range that
failed, so a caller never receives a fabricated adjustment for the
ranges past it.

Two entry points share that implementation, differing only in which
density the integration assumes as the projectile climbs: `SolveAngle`
holds the firing-site density, `SolveAngleELR` recomputes density per
step. The caller picks by calling — zero search uses `SolveAngle`,
`SolveInverseELR` refines through `SolveAngleELR`, and the cheap
`SolveInverse` performs no iteration at all. Everything else about the
search, including the shared tolerance and bounds, is identical.

## Seeds carry intent

Iteration needs a first guess, and each call site knows something
better than "zero" about where the answer lies.

- **Zero seeds from an aerodynamic drop estimate.** Rather than starting
  at zero or pure vacuum parabola, the seed adds the sight climb angle
  `atan((optic_height + impact_height) / R)`, a first-order drag-adjusted
  drop estimate `(0.5 * g * R / v²) * (1 + (2/3) * k_drag * R)`, and
  subtracts `aerodynamic_jump`. It is clamped to the search bounds
  (`±45°`) before use.
- **Inverse seeds from the forward solve and continuation.** A forward solve
  already reports how far the shot lands off at that range. Applying the same
  one geometric step to the zero angle with that error corrects the zero into a
  near-miss guess for the target. The cheap `SolveInverse` stops there;
  `SolveInverseELR` adds quadratically extrapolated ELR discrepancy `δ(R)` from
  prior rows (see [Inverse Solving](inverse-solving.md)) and hands that warm
  seed to the lapse-scaled iteration, falling back to the raw cheap seed if an
  extrapolated seed fails to converge.

One subtlety is deliberately inside the trajectory rather than at each
call site: aerodynamic jump is added to the launch angle when the
initial velocity is built. So the angle the solver searches over is the
*mechanical* angle the shooter thinks in, and both the zero and the
inverse adjustments inherit jump identically. Neither caller has to
remember to apply it, which is one more way the two paths cannot drift.

## The Lateral Zero

Just as the vertical zero angle $\theta$ converges the trajectory to cross the optical line-of-sight in elevation at zero range $R_0$, a lateral zero azimuth $\phi$ converges the trajectory to cross the sight plane laterally:

```text
r_y(θ, φ) = Y_at_range(θ, φ) - optic_height - impact_height
r_z(θ, φ) = Z_at_range(θ, φ) - optic_offset
```

When no lateral perturbation is active (no crosswind, Coriolis, or inclined lateral offset), azimuth is computed analytically (or fixed at `0.0` when centered) and `BuildZeroAngle` solves elevation alone via 1D `SolveAngle`. When lateral coupling is present without an explicit `zero_azimuth_moa`, `BuildZeroAngle` dispatches to `SolveZeroAngles`, which updates elevation $\theta$ and azimuth $\phi$ simultaneously from a single trajectory integration per iteration through the same shared tolerance, bounds, step budget, and safeguarded secant/geometric updates.

- **Convergence with lateral offset:** When the optic is offset laterally (e.g., $1.5\text{ in}$ to the right, $Z = +0.125\text{ ft}$), the bore must angle towards the right ($\phi > 0$) by approximately $\operatorname{atan}(\text{optic\_offset} / R_0)$ so that the trajectory intersects the sight plane at $R_0$.
- **Convergence in wind:** If zeroing in crosswind, Coriolis, or sheared wind, `SolveZeroAngles` absorbs both vertical drop and lateral drift at $R_0$ simultaneously, matching real-world zeroing practice where the shooter dials elevation and windage dead-on at the zero range.

## Why sharing matters

**Consistency.** The zero a rifle is zeroed with and the adjustments
that assume that zero come out of identical tolerance, bounds, iteration
policy, and jump handling. Split the routine and each of those becomes a
place the two can disagree.

**Maintenance.** A fix to convergence behavior, a change to the bounds,
or a new guard inside the shared step/bound helpers applies consistently
across zero-finding and inverse solving (1D `SolveAngleWithFire` and 2D
`SolveZeroAnglesWithFire` are sibling loops sharing the same tolerance,
bounds, `ComputeSecantOrGeometricStep`, `FastInverseAngle`, and
per-trajectory step cap).

## What backs it up

The solver tests pin the properties the design depends on:

- **Round-trip.** Firing at a solved angle reproduces the height that
  angle was solved for, so the residual means what the formula says it
  means.
- **Builder and solver agree.** The zero the builder computes is
  identical to calling the shared routine directly, so the builder
  adds no drift of its own on the way in.
- **Iteration earns its keep.** The ELR refined answer starts from the
  single geometric step and agrees with it where the lapse correction
  is small, including when aerodynamic jump is nonzero. Where lapse
  scaling matters — long, high shots — the iteration is allowed to
  depart from the closed-form answer, because that departure is the
  whole point of the ELR path.
- **The two density variants agree** where both are valid, so for
  ordinary trajectories the fast and ELR operations stay close. Where
  they do not agree, the caller chose which physics to pay for by
  choosing which operation to call.

## Related

- [Adams-Bashforth Integration](adams-bashforth-integration.md): the integrator that fires each candidate
  trajectory.
- [Drag Model](drag-model.md): the curve the integration
  flies against.