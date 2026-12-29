# lob

[![pub.dev](https://img.shields.io/pub/v/lob.svg)](https://pub.dev/packages/lob) [![CI](https://github.com/joelbenway/lob/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/joelbenway/lob/actions/workflows/ci.yml) [![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://github.com/joelbenway/lob/blob/master/COPYING.md)

Exterior ballistics calculation library providing Dart and Flutter bindings for the GPL-3.0-or-later [`lob`](https://github.com/joelbenway/lob) C++ library.

## Installation

Requires Dart 3.10 or newer (Flutter 3.38 or newer):

```sh
dart pub add lob
```

Or for Flutter projects:

```sh
flutter pub add lob
```

## Quick Start

```dart
import 'package:lob/lob.dart';

Future<void> main() async {
  await initializeLob();

  final builder = Builder();
  Context? ctx;
  try {
    builder
      ..ballisticCoefficientPsi(0.243)
      ..bcDragFunction(DragFunction.g7)
      ..diameterInch(0.308)
      ..massGrains(168)
      ..initialVelocityFps(2700)
      ..zeroDistanceYds(100.0);

    ctx = builder.build();

    // Forward trajectory in yards (drop and deflection in inches).
    for (final row in ctx.solveYds([0, 100, 200, 300])) {
      print(
        '${row.rangeYds.toStringAsFixed(0)} yd: '
        'drop ${row.elevationInch.toStringAsFixed(2)} in, '
        'vel ${row.velocityFps} fps',
      );
    }

    // Inverse sight adjustments in yards (elevation and windage in MOA).
    for (final row in ctx.solveInverseYds([100, 200, 300])) {
      print(
        '${row.rangeYds.toStringAsFixed(0)} yd: '
        'dial ${row.elevationMoa.toStringAsFixed(2)} MOA up',
      );
    }
  } finally {
    ctx?.dispose();
    builder.dispose();
  }
}
```

> **Flutter tip:** `package:flutter/material.dart` also exports a `Builder` widget. In Flutter files that import both libraries, prefix the `lob` import (`import 'package:lob/lob.dart' as lob;`) or hide Flutter's widget (`import 'package:flutter/material.dart' hide Builder;`).

## Forward, Inverse, and ELR Solvers

`Context` provides eight solver methods covering distance units (`Ft` in whole feet, `Yds` in yards), solver direction, and atmospheric lapse modeling:

- **Forward solvers** (`solveFt`, `solveYds`): Return a `List<ForwardRow>` with `rangeFt`, `rangeYds`, `velocityFps`, `energyFtLbs`, `elevationInch`, `deflectionInch`, `timeOfFlightSec`, and `mach` (computed binding-side as `velocityFps / context.speedOfSoundFps`; core C/C++ users compute `velocity / LobContextSpeedOfSoundFps(&ctx)`).
- **Inverse solvers** (`solveInverseFt`, `solveInverseYds`): Return a `List<InverseRow>` with `elevationMoa` and `deflectionMoa` sight dial adjustments (alongside arrival `velocityFps`, `energyFtLbs`, `timeOfFlightSec`, and `mach`) using a closed-form geometric correction on top of the forward solution.
- **Extended Long Range (ELR) solvers** (`solveElrFt`, `solveElrYds`, `solveInverseElrFt`, `solveInverseElrYds`): Continuously recalculate ambient air density, pressure, and speed of sound along the flight path as altitude changes; `solveInverseElr*` solves each nonzero range with lapse-scaled atmosphere recalculation for all core output fields. Row `mach` in bindings uses firing-site `context.speedOfSoundFps`.

Requested ranges must be non-negative and strictly ascending. If a projectile falls short or hits a configured minimum speed, minimum energy, or maximum time limit, the solvers return only the reached rows without throwing.

`Context` also exposes read-only derived values from the build: `speedOfSoundFps`, `airDensityLbsPerCuFt`, `gravityFpsSq`, `zeroAngleMoa`, `zeroAzimuthMoa`, `stabilityFactor` (`NaN` if unset), `aerodynamicJumpMoa` (`0.0` if no crosswind/spin), and `splineCoefficients()` (owned `Float32List` of 60 pre-scaled spline floats with BC and atmosphere reference baked in, matching `Builder.splineCoefficients(...)`).

## Wind Profiles

Model multi-point downrange wind with `Builder.windProfile(...)` using `WindPoint` instances (`originDeg` is the direction air blows *from*; use `Builder.windProfileHeading(...)` to interpret `originDeg` as heading *toward*) and optional power-law boundary layer shear via `Builder.windShearExponent(...)`. For uniform wind, `Builder.windHeadingDeg(...)` / `Builder.windHeadingClock(...)` specify the direction air blows *toward* (`0.0°` / `12` o'clock = tailwind / `+X`, `90.0°` / `3` o'clock = left-to-right / `+Z` shooter's right, `180.0°` / `6` o'clock = headwind / `-X`, `270.0°` / `9` o'clock = right-to-left / `-Z` shooter's left), while `Builder.windOriginDeg(...)` / `Builder.windOriginClock(...)` specify the direction air blows *from* (`0.0°` / `12` = headwind / `-X`, `90.0°` / `3` = right-to-left / `-Z`, last setter wins; finite degrees in `[-360, 360]`). Positive `deflectionInch` and positive `opticLateralOffsetInches` both correspond to `+Z` (the shooter's right):

```dart
import 'package:lob/lob.dart';

Future<void> main() async {
  await initializeLob();

  final builder = Builder();
  Context? ctx;
  try {
    builder
      ..ballisticCoefficientPsi(0.243)
      ..bcDragFunction(DragFunction.g7)
      ..initialVelocityFps(2700)
      ..zeroDistanceYds(100.0)
      ..windProfile([
        const WindPoint(
          rangeFt: 0.0,
          originDeg: 90.0,
          speedMph: 8.0,
          heightFt: 5.0,
        ),
        const WindPoint(rangeFt: 1500.0, originDeg: 75.0, speedMph: 12.0),
      ])
      ..windShearExponent(0.143);

    ctx = builder.build();
    final rows = ctx.solveYds([300, 600, 900]);
    print(rows);
  } finally {
    ctx?.dispose();
    builder.dispose();
  }
}
```

## Error Handling

Input-range and shape checks fail fast with `ArgumentError`, while native builder validation rejects invalid configurations by throwing `LobError` from `Builder.build()`. Switch on `LobError.errorCode` (`LobErrorCode?`, which is `null` for unrecognized future ABI codes):

```dart
try {
  final ctx = builder.build();
  // ...
  ctx.dispose();
} on LobError catch (e) {
  switch (e.errorCode) {
    case LobErrorCode.ballisticCoefficientRequired:
      print('Missing ballistic coefficient: ${e.message}');
    case LobErrorCode.initialVelocityRequired:
      print('Missing muzzle velocity: ${e.message}');
    case LobErrorCode.launchAngleRequired:
      print('Missing zero distance or launch angle: ${e.message}');
    case _:
      print('Configuration error (${e.name}, code ${e.code}): ${e.message}');
  }
}
```

## Unit Conversions

Native solver inputs and outputs use customary U.S. units, and the package exports 43 conversion helpers backed by the C library:

```dart
import 'package:lob/lob.dart';

final fps = mpsToFps(820.0);
final grains = gToGrain(10.89);
final mils = moaToMil(12.5);
final tempF = degCToDegF(20.0);
final inHg = mbarToInHg(1013.25);
final yds = mToYd(500.0);
final moa = milToMoa(3.6);
```

## Resource Management

Both `Builder` and `Context` expose an idempotent `dispose()` method to release underlying native (`calloc`) or WebAssembly (`malloc`) memory deterministically, so calling `dispose()` in a `try`/`finally` block is strongly recommended. As a fallback safety net on garbage collection, native `Context` handles attach a `NativeFinalizer`, while native `Builder` handles (which must invoke `LobBuilderDestroy` and release retained input arrays) and Web handles attach a best-effort `dart:core` `Finalizer` (which Dart does not guarantee will run at isolate-group shutdown). Calling any method after `dispose()` throws `StateError`.

## Platform Support

`lob` supports all Dart and Flutter targets:

- **Native (Android, iOS, Linux, macOS, Windows, embedded Linux, and pure Dart CLI/server):** Uses a Dart Build Hook (`hook/build.dart` with `native_toolchain_c`) and `dart:ffi` `@Native` bindings to compile the bundled C++14 sources for the host or target platform. Requires an active C++14 toolchain for your target (e.g., Clang/GCC on Linux, Xcode on macOS/iOS, MSVC on Windows, or Android NDK via Flutter).
- **Web:** Uses `dart:js_interop` with an embedded standalone WebAssembly module (`lob_standalone.wasm`) requiring no external runtime asset configuration. Call `await initializeLob()` once before using any `lob` API on Web (it is also safe and idempotent on native platforms).

## Documentation

Full API and OKF conceptual documentation is available on [pub.dev](https://pub.dev/documentation/lob/latest/) and in the project's [Technical Reference](https://joelbenway.github.io/lob/docs/):

- [Dart & Flutter API Reference](https://joelbenway.github.io/lob/docs/group__api__dart.html)
- [Builder Reference](https://joelbenway.github.io/lob/docs/classlob__dart_1_1Builder.html)
- [Context Reference](https://joelbenway.github.io/lob/docs/classlob__dart_1_1Context.html)
- [LobError Reference](https://joelbenway.github.io/lob/docs/classlob__dart_1_1LobError.html)

## License

`lob` is offered under a dual-licensing model:

- **Open Source:** Licensed under the GNU General Public License v3 or later ([`COPYING.md`](https://github.com/joelbenway/lob/blob/master/COPYING.md)).
- **Commercial License:** Available from **4th Box LLC** for proprietary products, closed-source integrations, or environments that cannot comply with GPLv3 copyleft terms ([`COMMERCIAL.md`](https://github.com/joelbenway/lob/blob/master/COMMERCIAL.md))—visit [joel.benway.me](https://joel.benway.me) for details.
