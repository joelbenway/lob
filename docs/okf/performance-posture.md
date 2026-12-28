---
type: DesignDecision
title: Performance Posture
description: Speed from modeling choices, measured per trajectory.
tags: [performance]
generated: {by: human:joel, at: 2026-10-09T00:00:00Z}
verified: [{by: human:joel, at: 2026-10-09T00:00:00Z}]
status: draft
---

# Performance Posture

Speed comes from modeling choices, not heroic optimization. Standard
drag tables are resampled once onto a small set of smooth spline knots,
so each evaluation is a handful of branch-light arithmetic ops rather
than a table walk. The curve view caches its segment index, which pays
because Mach usually falls monotonically through a flight (while still
handling occasional reversals such as tailwind or steep downhill
acceleration). The hot path has no heap, no exceptions, and no virtual
calls.

No universal speed claim is made here: the benchmark tree reproduces
the comparisons locally, and per-trajectory measurement beats any
published figure. Instruction counts from the benchmark suite are
tracked in CI, so a change that costs the hot path shows up as a
regression before it merges. The cachegrind suite tracks 12 cases
covering builder variants (including Boatright and zero searches) and
the solver operations (`solve_basic`, `solve_wind_shear`, `solve_elr`,
`solve_inverse`, `solve_inverse_elr`, and `solve_inverse_elr_long`), so
the price of fidelity stays visible next to the price of speed.
