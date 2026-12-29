## 0.18.0

- **Breaking (ABI):** Remove `mach` from core `LobOutput` (`48` → `40` bytes). `ForwardRow.mach` and `InverseRow.mach` remain on Dart rows and are computed binding-side as `velocityFps / context.speedOfSoundFps` (firing-site speed of sound on both flat and ELR rows).
- **Breaking (ABI):** Default `Builder.windProfile` to meteorological origin (direction air blows *from*), rename `WindPoint.headingDeg` (`LobWindPoint.heading_deg`) to `originDeg` (`origin_deg`), and add `Builder.windProfileHeading` to interpret `originDeg` as wind heading (*toward*).
- Add `Builder.windOriginClock` and `Builder.windOriginDeg` for uniform origin-based wind input (symmetric `[-360, 360]` degree bounds).
- Add read-only `Context` accessors: `speedOfSoundFps`, `airDensityLbsPerCuFt`, `gravityFpsSq`, `zeroAngleMoa`, `zeroAzimuthMoa`, `stabilityFactor`, `aerodynamicJumpMoa`, and `splineCoefficients()`.
- Compute local gravity from WGS 84 Somigliana normal gravity and Cassinis height dependence when latitude or firing-site altitude is supplied (scaled in flight in ELR solvers; adds `gravity_c1`/`gravity_c2` to `LobContext`).
- Advance ABI epoch check to `0.18.x`.

## 0.17.0

- Widen `Builder.initialVelocityFps` (`LobBuilderInitialVelocityFps` and `LobContext.velocity`) to `double`, supporting fractional muzzle velocities in `(0, 65535]`.
- Widen `ForwardRow.velocityFps` and `InverseRow.velocityFps` (`LobOutput.velocity`) to `double` and add `mach` (`LobOutput.mach`) computed from the solver's local speed of sound.
- Advance ABI epoch check to `0.17.x`.
- Rename `Builder.windHeading` to `Builder.windHeadingClock` to align with `windHeadingDeg`.

## 0.16.6

- Fix mirrored `OpticLateralOffsetInches` sign mapping so positive values map to `+Z` (shooter's right) and align frame, wind-heading, and API documentation across C/C++, WASM, Python, and Dart.

## 0.16.5

- Harden `LobBuilder` domain validation and solver termination guards discovered via libFuzzer fuzzing.
- Restore `version` in `dart/pubspec.yaml` (verified against `CMakeLists.txt` during staging) so `pana` repository URL checks succeed.

## 0.16.4

- Achieve 100% MC/DC and 100% line coverage across `include/lob/` and `source/` and enforce the coverage gate in CI.

## 0.16.3

- Upgrade the shared angle solver to safeguarded Secant iteration and add quadratic continuation seeding in `SolveInverseELR`.

## 0.16.2

- Replace Heun trajectory integration with 1-eval third-order Adams-Bashforth and cubic Hermite dense output (~20-29% fewer solver instructions).
- Point `pubspec.yaml` `repository` URL to the `dart/` subdirectory.

## 0.16.1

- Initial Dart & Flutter bindings release for `lob`.
