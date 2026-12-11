---
type: DesignDecision
title: Adams-Bashforth Integration
description: Fixed-step third-order multistep integration with cubic Hermite dense output.
tags: [numerics, integration]
generated: {by: human:joel, at: 2026-10-09T00:00:00Z}
verified: [{by: human:joel, at: 2026-10-09T00:00:00Z}]
status: stable
---

# Adams-Bashforth Integration

lob advances trajectories with a **fixed-step third-order Adams-Bashforth
(AB3) multistep integrator**, bootstrapped by two fourth-order Runge-Kutta
(RK4) startup steps and paired with **$O(h^4)$ cubic Hermite dense output**
at requested ranges. Time of flight rides along as an integrated component,
not a post-step estimate.

Historically, lob started with Heun's method following Ballistic Research
Laboratory experience via McCoy (*Modern Exterior Ballistics*). Moving to
AB3 preserves the fixed-step predictability of that design while cutting
steady-state cost in half:

- **One RHS evaluation per step instead of two (or four).** RK4 evaluates
  the trajectory derivative four times per step and Heun evaluates it twice
  (discarding its second stage). AB3 reuses the previous two derivatives via
  a compact ring buffer, requiring a single right-hand-side evaluation per
  steady-state step.
- **Higher accuracy at the same caller-chosen step size.** Across smooth
  segments of the PCHIP drag spline, AB3 achieves $O(h^3)$ convergence
  instead of Heun's $O(h^2)$ while remaining well inside its real stability
  interval ($[-0.545, 0]$ vs. exterior ballistics' $|h\lambda| \lesssim 0.03$).
- **Uniform stepping with dense output.** Rather than shortening steps to
  land on intermediate requested ranges (which would disrupt uniform
  multistep weights), the stepper strides uniformly and evaluates cubic
  Hermite dense output whenever a target range falls inside a step, caching
  the endpoint derivative so the following AB3 step pays zero extra work.

Stateless `EulerStep`, `HeunStep`, and `RungeKuttaStep` helpers remain in
`source/ode.hpp` alongside `AdamsBashforthStart` / `AdamsBashforthStep` and
`benchmark/ode.cpp` for reference and direct comparison. See
[Integration Accuracy and Step Size](integration-accuracy.md) for accuracy
notes.
