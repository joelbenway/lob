---
type: Guide
title: Solver Input State Machine
description: Which solver questions to ask, when to skip them, and what each answer unlocks.
tags: [guide, inputs, ux, solver]
generated: { by: agent:opencode, at: 2026-10-22T00:00:00Z }
status: draft
---

# Solver Input State Machine

An interactive solver has two jobs: collect enough information to build
a context, and avoid asking questions whose answers cannot change the
result. The builder is deliberately permissive, so a flat form over its
whole surface becomes a wall of irrelevant boxes. This page defines the
questions, visibility rules, defaults, and skip behavior shared by the
web solver example and lobber.

The machine is a set of gates, not a fixed list. Each gate has a trigger
(the user chooses the capability), required inputs, per-field visibility
rules, and a skip behavior. Skipping a gate means omitting its builder
calls entirely, not filling them with `NaN` or zero: the builder's
documented defaults apply. Changing an upstream answer clears answers
that depended on it.

The machine describes questions, not presentation. A wizard can ask one
gate at a time; a progressive form can reveal the same gates in place.
The order below is the recommended reading order.

The web solver example exposes the standard gates (`bc`, `bands`, and
`table`); native spline coefficients are supported via JSON in `lobber`
and the library APIs. lobber can render the same gates
as prompts and does not need to show every field at once.

## Core path

Every build needs a drag source, a muzzle velocity, and a zero. The
application also needs ranges to solve.

| Step | Question                       | Required | Default                            |
| ---- | ------------------------------ | -------- | ---------------------------------- |
| 1    | Which drag source do you have? | Yes      | Standard BC                        |
| 2    | Muzzle velocity                | Yes      | None                               |
| 3    | How is the rifle zeroed?       | Yes      | Zero distance, 100 yd (UI default) |
| 4    | Which ranges?                  | Yes      | 0 to 1000 yd by 100 yd             |

The builder itself has no default for velocity or zero. Those defaults
belong to the application. The drag source default (standard BC with G1)
comes from the builder.

## Drag source gate

This gate is mutually exclusive. Ask exactly one source, then only the
fields that source uses. The last drag-setting call wins inside the
builder, so the implementation must not leave a previous source's call
in the chain.

| Source               | Ask                                                           | Do not ask                              | Notes                                                                                                             |
| -------------------- | ------------------------------------------------------------- | --------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Single BC            | Ballistic coefficient; drag function; BC atmosphere           | Bands, table, coefficients              | Drag function defaults to G1; BC atmosphere defaults to Army Standard Metro                                       |
| BC velocity bands    | Two to sixteen velocity/BC rows; drag function; BC atmosphere | Single BC                               | Velocities must be positive and strictly increasing; BCs finite in [1e-4, 1e5] psi; highest velocity below Mach 5 |
| Custom Mach/Cd table | Two or more Mach/Cd rows                                      | Single BC, drag function, BC atmosphere | Mach non-negative and strictly increasing; Cd non-negative; the table replaces the standard curve                 |
| Native coefficients  | The 60 drag-curve coefficients                                | Single BC, drag function, BC atmosphere | Expert gate; coefficients must be finite and yield non-negative drag across every spline segment                  |

The drag function selects the base curve for the standard and band
sources. The BC atmosphere reference converts a coefficient measured
against Army Standard Metro into the ICAO reference. Neither applies to
a custom table or native coefficients, which replace the curve outright.

## Projectile detail gate

Ask how much the user knows about the bullet, not for every geometry
field at once. Each tier includes the previous one.

| Tier          | Ask                                                                                            | Unlocks                                                                       |
| ------------- | ---------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------- |
| BC only       | Nothing                                                                                        | Drag, gravity, wind, atmosphere; energy is not meaningful                     |
| Mass          | Mass in grains                                                                                 | Muzzle energy and the minimum-energy stop condition                           |
| Stability     | Mass, diameter, length, twist                                                                  | Miller stability factor and the Litz aerodynamic jump when a crosswind exists |
| Full geometry | Stability fields plus nose length, meplat diameter, base diameter, tail length, and ogive Rt/R | Boatright spin drift and the higher-fidelity crosswind aerodynamic jump       |

Full geometry is only meaningful after the stability tier. If the full
set is incomplete, the builder still produces a context; it falls back
to the simpler aerodynamic jump and leaves the higher-fidelity spin
drift unavailable. The UI should say which model is active rather than
silently pretending the missing data was used.

The minimum-energy stop condition is visible only when mass is present;
energy cannot be derived from a velocity alone.

## Zero gate

A zero is either a distance or an angle, never both.

| Question                       | Visible when       | Default                         |
| ------------------------------ | ------------------ | ------------------------------- |
| Zero source: distance or angle | Always             | Distance                        |
| Zero distance                  | Source is distance | 100 yd (UI default)             |
| Zero impact height             | Source is distance | 0 in                            |
| Zero angle                     | Source is angle    | None                            |
| Sight height                   | Always             | 1.5 in                          |
| Sight lateral offset           | Always             | 0 in (positive = right of bore) |

Sight height and lateral offset still affect reported elevation and deflection when an explicit zero angle is supplied; they are not part of the explicit angle value. Switching zero sources must clear the other source's fields so a stale value cannot be sent.

### Zero-state rules

Zeros are recorded in the system frame. Both build solves (`BuildZeroAngle` and `BuildZeroAzimuth`) run against the sight planes. When `zero_azimuth_moa` is explicitly supplied, it takes precedence over all other lateral zero rules, and the lateral angle equals the supplied value (after range checking). The table below applies when `zero_azimuth_moa` is unset.

| caller set                                             | vertical angle                                       | lateral angle                                                                            |
| ------------------------------------------------------ | ---------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| explicit `zero_azimuth_moa` (any other zero fields)    | per vertical rules below                             | use given azimuth angle directly                                                         |
| nothing (no zero)                                      | N/A — required error `kLaunchAngleRequired`          | —                                                                                        |
| zero distance (± impact height)                        | solved via `BuildZeroAngle`, absorbing elevation air | solved via `BuildZeroAzimuth`, absorbing lateral air / offset                            |
| `zero_angle_moa` alone (portable zero)                 | use given angle                                      | 0 — offset treated as pure plane shift; documented limitation                            |
| `zero_angle_moa` + zero distance                       | use given angle, ignore distance                     | geometric lateral solve without air: $\phi = \operatorname{atan}(\text{anchor}_z / R_0)$ |
| explicit zero angle, explicit distance, and offset = 0 | unchanged                                            | 0 (identical to prior behavior)                                                          |

## Atmosphere gate

Ask where the weather numbers came from. The builder can derive missing
pressure and temperature from altitude, or accept measurements taken at
a different place.

| Source                                 | Ask                                                   | Visible when                                                                                                      | Default                                              |
| -------------------------------------- | ----------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------- |
| Standard atmosphere                    | Nothing                                               | Always an option                                                                                                  | Sea-level ISA                                        |
| Altitude                               | Firing-site altitude; humidity                        | Source is altitude                                                                                                | Altitude required for this source; humidity optional |
| Measured                               | Pressure, temperature, humidity, firing-site altitude | Source is measured                                                                                                | Each field optional; missing values fall back to ISA |
| Measurements away from the firing site | Barometer altitude; thermometer altitude              | Source is measured, the corresponding measurement was supplied, and the user says it was taken away from the site | Required when away; hidden otherwise                 |

Pressure and temperature are independent: the user may supply one and
let the other derive from altitude. The firing-site altitude also drives
the dynamic density lapse along the trajectory, so it matters even when
pressure and temperature are supplied. Barometer and thermometer
altitudes only adjust their corresponding measurement.

## Wind gate

This gate is mutually exclusive: none, uniform, or profile. Do not send
uniform fields after a profile or the uniform mode wins.

| Source  | Ask                                                                                           | Notes                                                                                                                         |
| ------- | --------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| None    | Nothing                                                                                       | Windage and crosswind effects are zero                                                                                        |
| Uniform | Wind speed; heading or origin                                                                 | Ask direction only when speed is nonzero; clock angle 1 through 12 or degrees (`WindHeading*` = toward, `WindOrigin*` = from) |
| Profile | Range, origin angle (`origin_deg`), speed, and optional height for each point; shear exponent | First range must be 0; ranges strictly increasing; at most eight points; origin-based (`direction air blows from`)            |

Uniform wind heading is a clock angle by convention in lobber, but the
builder also accepts degrees and origin-based setters (`WindOrigin*`).
Pick one presentation and do not mix them.

The shear exponent defaults to zero (disabling height scaling exactly).
In the UI, it is typically shown alongside a wind profile that supplies
heights, though inside the solver a nonzero exponent also scales wind
with projectile height above the shot plane even when profile heights
are omitted (1-ft reference) or for uniform wind. A muzzle crosswind is
what enables aerodynamic jump; a pure headwind or tailwind does not.

## Shot geometry and Earth gate

These are independent questions.

| Question                    | Visible when                                   | Default   |
| --------------------------- | ---------------------------------------------- | --------- |
| Range angle (up/down slope) | The user opts into shot geometry               | 0 degrees |
| Latitude                    | Always optional (required when Coriolis is on) | None      |
| Include Coriolis?           | Always an option                               | No        |
| Azimuth                     | Coriolis is on                                 | None      |

Latitude (and/or firing-site altitude) alone enables WGS 84 Somigliana
normal gravity and Cassinis height dependence (held constant in
fixed-density solvers, scaled in flight in ELR solvers). Coriolis still
requires both latitude and azimuth; when Coriolis is off, latitude can
be supplied on its own and azimuth is skipped. Range angle rotates
gravity and the wind frame; it is not part of Coriolis.

## Solver controls gate

These controls change how the solve runs, not what is being solved.
Keep them behind an advanced gate and default them off.

| Question       | Visible when                                 | Default             |
| -------------- | -------------------------------------------- | ------------------- |
| Maximum time   | Advanced controls are on                     | No limit            |
| Minimum speed  | Advanced controls are on                     | No limit            |
| Minimum energy | Advanced controls are on and mass is present | No limit            |
| Step size      | Advanced controls are on                     | 1 yd (builder zero) |

When both minimum speed and minimum energy are set, the solver uses the
larger implied speed. A stop condition can make the result shorter than
the requested range list; report that explicitly rather than presenting
a partial table as complete.

## Capability ladder

| Capability          | Requires                                       | What it changes                                                                                   |
| ------------------- | ---------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| Basic trajectory    | Drag source, velocity, zero                    | Drag, gravity, and standard-atmosphere defaults                                                   |
| Muzzle energy       | Mass                                           | Reported energy and the minimum-energy stop                                                       |
| Stability           | Mass, diameter, length, twist                  | Stability factor and Litz aerodynamic jump                                                        |
| Full spin model     | Stability plus full geometry                   | Boatright spin drift and the higher-fidelity crosswind jump                                       |
| Dynamic density     | Firing-site altitude                           | Density and speed-of-sound change along the trajectory                                            |
| Measured atmosphere | Pressure, temperature, or humidity             | Replaces the ISA defaults; station altitudes adjust measurements to the firing site               |
| Windage             | Uniform or profile wind                        | Lateral deflection and crosswind aerodynamic jump                                                 |
| Local gravity       | Firing-site altitude or latitude               | WGS 84 Somigliana normal gravity and Cassinis height dependence (scaled in flight in ELR solvers) |
| Coriolis            | Latitude and azimuth                           | Earth-rotation correction                                                                         |
| Stop conditions     | Maximum time, minimum speed, or minimum energy | Earlier termination and fewer output rows                                                         |
| Fine integration    | Step size                                      | Accuracy and cost trade-off                                                                       |

## Defaults and omissions

| Input                   | Omitted means                                              |
| ----------------------- | ---------------------------------------------------------- |
| Drag function           | G1                                                         |
| BC atmosphere reference | Army Standard Metro                                        |
| Sight height            | 1.5 in                                                     |
| Zero impact height      | 0 in                                                       |
| Weather                 | Sea-level ISA; humidity at the ISA default                 |
| Wind                    | Calm, uniform mode                                         |
| Wind shear              | 0 (disabled exactly)                                       |
| Range angle             | 0 degrees                                                  |
| Latitude                | Standard gravity (45° used when only altitude is supplied) |
| Coriolis                | Off                                                        |
| Maximum time            | No limit                                                   |
| Minimum speed           | 0 (stops only if speed drops to 0)                         |
| Minimum energy          | No limit                                                   |
| Step size               | 1 yd                                                       |
| Mass                    | Energy is not meaningful                                   |
| Projectile geometry     | No stability or spin model                                 |

## Presentation rules

- Ask gates in the order above. A gate that is off hides all of its
  fields; a field whose prerequisite is missing is hidden, not disabled.
- Do not send a builder call for a hidden field. Omission is the
  mechanism that selects the default.
- When an upstream answer changes, clear the answers that depended on
  it before showing the new path. This is most important for drag source,
  zero source, and wind source.
- Show a review before solving: supplied values versus defaults, and
  which model tiers are active. This is where the user discovers that a
  blank geometry field means no spin drift, not zero spin drift.
- Validate only what the builder cannot express well, such as required
  fields and mutually exclusive choices. Let the builder report its own
  error codes for ranges and cross-field rules. It reports one error at
  a time.
- A wizard should preserve answers when moving Back, but still apply the
  clearing rule when a choice actually changes.

## Related

- [Builder Pattern](builder-pattern.md): the mutating half of the
  configuration lifecycle.
- [Ballistic Coefficient](ballistic-coefficient.md): single and
  velocity-dependent coefficients.
- [BC/Velocity-Band Transformation](bc-velocity-band-transformation.md):
  how a band table becomes one curve.
- [Atmospheric Model](atmospheric-model.md): what pressure, temperature,
  humidity, and altitude do.
- [Wind and Coriolis](wind-and-coriolis.md): the corrections these gates
  control.
- [Integration Accuracy and Step Size](integration-accuracy.md): the
  cost of the step-size control.
- [Inverse Solving](inverse-solving.md): the output mode that can share
  the same context.
