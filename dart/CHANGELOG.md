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
