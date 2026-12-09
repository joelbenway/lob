---
type: DesignDecision
title: Heun Integration
description: Second-order one-step integration, per BRL experience.
tags: [numerics, integration]
generated: {by: human:joel, at: 2026-10-09T00:00:00Z}
verified: [{by: human:joel, at: 2026-10-09T00:00:00Z}]
status: stable
---

# Heun Integration (Superseded by AB3 + Cubic Hermite Dense Output)

lob originally integrated trajectories with Heun's method, a one-step
second-order predictor-corrector following Ballistic Research Laboratory
experience via McCoy (*Modern Exterior Ballistics*). The solver now
advances trajectories with a **fixed-step third-order Adams-Bashforth
(AB3) multistep integrator** (bootstrapped with two RK4 startup steps)
paired with **$O(h^4)$ cubic Hermite dense output** at requested ranges.

Why AB3 replaces Heun while keeping the fixed-step philosophy:

- **One RHS evaluation per step instead of two.** Heun evaluates the
  trajectory derivative twice per step and discards the second stage;
  AB3 reuses the previous two derivative evaluations via a ring buffer,
  cutting steady-state RHS evaluations in half (`-20%` to `-29%` fewer
  Cachegrind instructions across solver benchmarks).
- **Higher order at the same caller-chosen step size.** Away from the
  15 PCHIP drag-spline knots, AB3 achieves $O(h^3)$ accuracy instead of
  Heun's $O(h^2)$ while staying well inside its real stability interval
  ($[-0.545, 0]$ vs. exterior ballistics' $|h\lambda| \lesssim 0.03$).
- **Uniform stepping with dense output.** Rather than shortening steps
  to land on intermediate requested ranges (which would reset multistep
  history), the stepper strides uniformly and evaluates cubic Hermite
  dense output when a target range falls inside a step, caching the
  endpoint derivative for zero wasted work on the next step.

The stateless `HeunStep` / `SolveStep` / `SolveStepELR` helpers and
`benchmark/ode.cpp` remain in the tree for reference and direct
comparison. See [Integration Accuracy and Step Size](integration-accuracy.md)
for accuracy notes.
