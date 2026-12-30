# @joelbenway/lob

[![npm](https://img.shields.io/npm/v/@joelbenway/lob.svg)](https://www.npmjs.com/package/@joelbenway/lob) [![CI](https://github.com/joelbenway/lob/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/joelbenway/lob/actions/workflows/ci.yml) [![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://github.com/joelbenway/lob/blob/master/COPYING.md)

Exterior ballistics calculation library, compiled from GPL-3.0-or-later C++ to WebAssembly.
Provides fluent JavaScript and TypeScript APIs for Node 20+ and modern standard browsers.

## Installation

```sh
npm install @joelbenway/lob
```

## Quick Start

```js
import { Builder, DragFunction } from "@joelbenway/lob";

// Configure a projectile and zero
const context = new Builder()
  .ballisticCoefficientPsi(0.243)
  .bcDragFunction(DragFunction.G7) // or string "G7"
  .diameterInch(0.308)
  .massGrains(168)
  .initialVelocityFps(2700)
  .zeroDistanceYds(100)
  .build();

// Forward trajectory in yards (returns drop and deflection in inches)
const forwardRows = context.solveYds([0, 100, 200, 300]);
for (const row of forwardRows) {
  console.log(
    `${row.rangeYds} yd: drop ${row.elevationInch} in, vel ${row.velocityFps} fps`,
  );
}

// Inverse sight adjustments in yards (returns elevation and windage in MOA)
const inverseRows = context.solveInverseYds([100, 200, 300]);
for (const row of inverseRows) {
  console.log(`${row.rangeYds} yd: dial ${row.elevationMoa} MOA up`);
}

// Release WebAssembly memory when finished
context.dispose();
```

## API Highlights

- **Unit-Bearing Names**: Quantities carry explicit unit suffixes (`diameterInch`, `initialVelocityFps`, `zeroDistanceYds`, `solveFt`, `solveYds`).
- **Forward vs Inverse Solutions**:
  - `solveFt(ranges)` / `solveYds(ranges)` return drop and deflection in **inches**.
  - `solveInverseFt(ranges)` / `solveInverseYds(ranges)` return elevation and windage corrections in **MOA**.
  - `solveInverse*` uses a closed-form geometric correction on top of the forward solution (no iteration).
- **Extended Long Range (ELR)**:
  - `solveELRFt`, `solveELRYds`, `solveInverseELRFt`, `solveInverseELRYds` continuously recalculate ambient air density, speed of sound, and (when latitude or firing-site altitude is supplied) local gravity at each integration step as projectile altitude changes.
- **Coordinate & Wind Signs**: Right-handed frame where `+X` is downrange, `+Y` is up, and `+Z` is to the shooter's right (positive `opticLateralOffsetInches` and positive `deflectionInch`). Wind heading (`windHeading*`) is the direction air blows _toward_ (`0°` / `12` = tailwind, `90°` / `3` = left-to-right toward `+Z`, `180°` / `6` = headwind, `270°` / `9` = right-to-left toward `-Z`); wind origin (`windOrigin*`, and `windProfile` via `originDeg`) is the direction air blows _from_ (`0°` / `12` = headwind, `90°` / `3` = right-to-left, `180°` / `6` = tailwind, `270°` / `9` = left-to-right).
- **Fall-Short Trajectories**: If a projectile stops on configured time, speed, or steep-trajectory limits before reaching distant ranges, solvers return only reached rows without throwing (without assuming ground impact or terrain).
- **Resource Management**: Instances manage WASM memory automatically via `FinalizationRegistry`, but explicit `dispose()` is recommended for predictable resource reclamation.

## Browser Usage

`@joelbenway/lob` runs directly in modern browsers (Chromium, Firefox, Safari) using native ES module imports without requiring a bundler:

```html
<script type="module">
  import { Builder, DragFunction } from "./path/to/lob/index.mjs";

  const context = new Builder()
    .ballisticCoefficientPsi(0.243)
    .bcDragFunction(DragFunction.G7)
    .massGrains(168)
    .initialVelocityFps(2700)
    .zeroDistanceYds(100)
    .build();

  const rows = context.solveYds([100, 200, 300]);
  console.log(rows);
</script>
```

**Hosting Requirements:**

- Web servers must serve `lob.wasm` with `Content-Type: application/wasm` so the browser can instantiate WebAssembly streaming.
- `index.mjs`, `lob.mjs`, and `lob.wasm` should reside in the same directory so Emscripten relative URL asset resolution succeeds without custom configuration.

## Context Accessors

`Context` exposes read-only derived values from the build: `speedOfSoundFps`, `airDensityLbsPerCuFt`, `gravityFpsSq`, `zeroAngleMoa`, `zeroAzimuthMoa`, `stabilityFactor` (`NaN` if unset), `aerodynamicJumpMoa` (`0` if no crosswind/spin), and `splineCoefficients()` (owned `Float32Array` of 60 pre-scaled spline floats with BC and atmosphere reference baked in, matching `Builder.splineCoefficients(...)`). Row `mach` is computed binding-side as `velocityFps / speedOfSoundFps` (using firing-site SOS on both flat and ELR rows).

For wind input, `windHeadingClock`/`windHeadingDeg` specify the direction air blows _toward_ (`12`/`0°` = tailwind `+X`, `3`/`90°` = left-to-right `+Z`), while `windOriginClock`/`windOriginDeg`/`windProfile` (via `originDeg`) specify the direction air blows _from_ (`12`/`0°` = headwind `-X`, `3`/`90°` = right-to-left `-Z`; last setter wins). `windHeadingDeg` and `windOriginDeg` accept finite degrees in `[-360, 360]`; `windProfile` `originDeg` accepts any finite angle and wraps modulo `360°`.

## Low-Level Raw API

For direct access to the underlying Emscripten C ABI functions, import the module factory from `@joelbenway/lob/raw`:

```js
import createLobModule from "@joelbenway/lob/raw";

const wasm = await createLobModule();
console.log(`lob version: ${wasm.UTF8ToString(wasm._LobVersion())}`);
```

## Documentation

Full class, method, and OKF conceptual documentation is available in the project's [Technical Reference](https://joelbenway.github.io/lob/docs/):

- [Builder Reference](https://joelbenway.github.io/lob/docs/classBuilder.html)
- [Context Reference](https://joelbenway.github.io/lob/docs/classContext.html)
- [LobError Reference](https://joelbenway.github.io/lob/docs/classLobError.html)

## License

`@joelbenway/lob` is offered under a dual-licensing model:

- **Open Source:** Licensed under the GNU General Public License v3 or later ([`COPYING.md`](https://github.com/joelbenway/lob/blob/master/COPYING.md)).
- **Commercial License:** Available from **4th Box LLC** for proprietary products or closed-source integrations—visit [joel.benway.me](https://joel.benway.me) for details.
