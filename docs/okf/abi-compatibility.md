---
type: DesignDecision
title: C ABI Compatibility Policy
description: Binary compatibility guarantees, SemVer ABI epochs, layout tiers, and FFI rules for include/lob/lob.h.
tags: [architecture, api, abi, ffi]
generated: { by: human:joel, at: 2026-12-06T00:00:00Z }
verified: [{ by: human:joel, at: 2026-12-07T00:00:00Z }]
status: stable
---

# C ABI Compatibility Policy

`include/lob/lob.h` is the sole binary interface boundary for `lob`.
The C++ wrapper (`include/lob/lob.hpp`) is header-only and adds no exported
symbols of its own; Python (`ctypes`), JavaScript/WebAssembly, Dart &
Flutter (`dart:ffi` / `dart:js_interop` WebAssembly), and future
language bindings all call through the C symbols declared in `lob.h`.
See [C ABI Narrow Waist](c-abi-narrow-waist.md) for the rationale behind this
architecture.

This policy defines which parts of the C ABI are stable, how breaking changes
map to Semantic Versioning and shared-library `SOVERSION`, and what contracts
callers and language bindings may rely on.

## ABI Surface Tiers

The public C header exposes three tiers with different binary coupling
characteristics:

1. **Tier 1 — Opaque Handles, Functions, and Fixed-Width Enums (Strongest
   Guarantee).**
   - Exported C functions (`LOB_EXPORT extern ...`): `LobVersion`,
     `LobBuilderSize`, `LobContextSize`, `LobContextError`, the eight
     derived-value context accessors (`LobContextSpeedOfSoundFps`,
     `LobContextAirDensityLbsPerCuFt`, `LobContextGravityFpsSq`,
     `LobContextZeroAngleMoa`, `LobContextZeroAzimuthMoa`,
     `LobContextStabilityFactor`, `LobContextAerodynamicJumpMoa`,
     `LobContextSplineCoefficients`), builder lifecycle
     (`LobBuilderInit`, `LobBuilderDestroy`, `LobBuilderCopy`,
     `LobBuilderReset`, `LobBuilderBuild`), builder setters, solve entry points
     (`LobSolve`, `LobSolveELR`, `LobSolveInverse`, `LobSolveInverseELR`), and
     scalar unit conversions.
   - Fixed-width `uint8_t` enum typedefs: `LobDragFunctionT`,
     `LobAtmosphereReferenceT`, `LobClockAngleT`, and `LobErrorT`.
   - Callers that size `LobBuilder` and `LobContext` at runtime via
     `LobBuilderSize()` and `LobContextSize()`, allocate 8-byte aligned
     buffers, and read build status via `LobContextError()` are insulated from
     internal `LobBuilder` and `LobContext` layout changes.

2. **Tier 2 — By-Value Data Structs (Fixed Layout).**
   - `LobWindPoint` (epoch `0.18`): four contiguous IEEE-754 `double` fields
     (`range_ft`, `origin_deg`, `speed_mph`, `height_ft`), no internal padding.
     Renamed `heading_deg` -> `origin_deg` to match origin-based `WindProfile`.
   - `LobOutput` (epoch `0.18`): `uint32_t range`, `uint32_t energy`,
     `double velocity`, `double elevation`, `double deflection`,
     `double time_of_flight`. Packing the two `uint32_t` fields
     ahead of the four `double` fields gives **zero internal padding** and an
     identical **40-byte** layout on both 4-byte and 8-byte `double` alignment
     ABIs (`range@0`, `energy@4`, `velocity@8`, `elevation@16`, `deflection@24`,
     `time_of_flight@32`). Mach is computed binding-side as
     `velocity / speed_of_sound_fps` (firing-site SOS via
     `LobContextSpeedOfSoundFps`; on ELR rows this uses firing-site SOS
     rather than local altitude SOS, unlike epoch `0.17`). (In epoch `0.17`,
     `mach` was present: 48
     bytes on both alignments. In epoch `0.16`, `velocity` was `uint16_t` and
     `mach` was absent: 40 bytes on 8-byte `double` alignment, 36 bytes on
     4-byte `double` alignment.)
   - Both structs are standard-layout and trivially copyable, enforced by
     compile-time `static_assert` checks in the library build. Any change to
     field order, field types, or alignment is a breaking ABI change.

3. **Tier 3 — Transparent C/C++ Context Layout (Tightly Coupled).**
   - `LobContext` (epoch `0.18`): adds `double gravity_c1` and
     `double gravity_c2` immediately after `k_lapse` for in-flight Cassinis
     gravity scaling in ELR solvers.
   - `LobContext`, `LobGravity`, `LobCoriolis`, `LobWindNode`, and compile-time
     sizing macros (`LOB_SPLINE_SEGMENTS`, `LOB_WIND_POINTS`,
     `LOB_BUILDER_BUFFER_SIZE`).
   - Exposed in `lob.h` so C and C++ callers can stack-allocate without heap
     allocation (see [No Dynamic Allocation](no-dynamic-allocation.md)) and
     inspect derived fields directly. The C++ header `lob.hpp` mirrors
     `LobContext` into `lob::Context` and verifies every field offset with
     `static_assert`.
   - Dynamic FFI bindings (Python, JS/WASM, Rust, Dart, and dynamically loaded
     OEM plugins) should treat `LobContext` and `LobBuilder` as opaque buffers
     sized with `LobContextSize()` / `LobBuilderSize()` rather than reading
     `LobContext` fields directly.

## Versioning and Shared-Library `SOVERSION`

`lob` uses a single version source of truth — `PROJECT_VERSION` in
`CMakeLists.txt` (`MAJOR.MINOR.PATCH`), exposed at runtime by `LobVersion()`.
There is no separate ABI counter; Semantic Versioning itself defines the ABI
compatibility boundary:

- **Pre-1.0 (`0.Y.Z`):** `0.Y` is the ABI compatibility epoch, and CMake sets
  shared-library `SOVERSION` to `0.Y` (e.g. `liblob.so.0.16`).
- **Post-1.0 (`X.Y.Z`):** `X` is the ABI compatibility epoch, and CMake sets
  shared-library `SOVERSION` to `X` (e.g. `liblob.so.1`).
- **Bundled Language Packages:** Python wheels (`LOB_PYTHON=ON`) omit
  `VERSION`/`SOVERSION` because `liblob` is shipped privately alongside the
  matching Python package; npm packages bundle the matching `lob.wasm`.

### Compatibility Matrix

| Release Type               | Tier 1 (Functions & Enums)                  | Tier 2 (`LobWindPoint`, `LobOutput`) | Tier 3 (`LobContext` & Macros) | Shared Library `SOVERSION` |
| :------------------------- | :------------------------------------------ | :----------------------------------- | :----------------------------- | :------------------------- |
| Pre-1.0 Patch (`0.Y.Z+1`)  | Preserved (bug fixes only)                  | Frozen                               | Frozen                         | Unchanged (`0.Y`)          |
| Pre-1.0 Minor (`0.Y+1.0`)  | Additive or breaking changes allowed        | May change                           | May change                     | Incremented (`0.Y+1`)      |
| Post-1.0 Patch (`X.Y.Z+1`) | Preserved (bug fixes only)                  | Frozen                               | Frozen                         | Unchanged (`X`)            |
| Post-1.0 Minor (`X.Y+1.0`) | Additive only (new symbols, appended enums) | Frozen                               | Frozen                         | Unchanged (`X`)            |
| Post-1.0 Major (`X+1.0.0`) | Breaking changes allowed                    | Breaking changes allowed             | Breaking changes allowed       | Incremented (`X+1`)        |

### What Counts as a Breaking ABI Change

Any of the following requires advancing the ABI epoch (minor bump during `0.x`,
major bump at `>= 1.0`):

- Removing or renaming an exported symbol, or changing any parameter or return
  type of an existing symbol.
- Reordering, removing, retyping, or changing the size or alignment of fields
  in `LobWindPoint`, `LobOutput`, `LobGravity`, `LobCoriolis`, `LobWindNode`,
  or `LobContext`.
- Changing `LOB_SPLINE_SEGMENTS`, `LOB_WIND_POINTS`, or increasing
  `LOB_BUILDER_BUFFER_SIZE` in a way that breaks stack-allocated C callers.
- Renumbering or reusing an existing `LobErrorT`, `LobDragFunctionT`,
  `LobAtmosphereReferenceT`, or `LobClockAngleT` enumerator value.

Purely additive changes (new `LOB_EXPORT` functions, or new `LobErrorT`
enumerators appended immediately before `kLobErrorNumberOfErrors`) preserve
binary compatibility and are permitted in post-1.0 minor releases (`X.Y+1.0`).

## Binary Contracts

### Calling Convention and Types

- All public symbols use C linkage (`extern "C"`) and the platform default C
  calling convention.
- Public signatures restrict parameter and return types to C99 fixed-width
  integers (`uint8_t`, `uint16_t`, `uint32_t`), `size_t`, IEEE-754 `float` and
  `double`, `const char*`, and pointers to public structs.
- `lob` never throws C++ exceptions across the C boundary and performs no
  dynamic heap allocation internally.

### Append-Only Enum Policy

- All enum typedefs are explicitly 1-byte unsigned (`uint8_t`).
- Every enumerator in `LobErrorT`, `LobDragFunctionT`,
  `LobAtmosphereReferenceT`, and `LobClockAngleT` has a pinned numeric value.
- Existing numeric values are never reordered, renumbered, or reused. New
  error codes are appended immediately before `kLobErrorNumberOfErrors`.
- Language bindings MUST tolerate unknown error codes (e.g., from a newer
  minor shared library) without crashing or indexing out of bounds.

### Memory Ownership, Alignment, and Lifetimes

- **`LobBuilder`:** Must be aligned to at least `alignof(double)` (8 bytes on
  64-bit targets and WebAssembly) and sized to at least `LobBuilderSize()`.
  Callers MUST initialize with `LobBuilderInit()`, copy only with
  `LobBuilderCopy()` (never raw `memcpy`), and clean up with
  `LobBuilderDestroy()`.
- **`LobContext`:** Must be aligned to at least `alignof(double)` and sized to
  at least `LobContextSize()`. A built `LobContext` is a self-contained,
  trivially copyable plain value with no external pointers or heap ownership.
  It may be freely copied with `memcpy`, requires no destructor, and is safe
  for lock-free concurrent reads across threads during `LobSolve*` calls (see
  [Solver Context](solver-context.md)).
- **Borrowed Builder Inputs:** Pointers passed to `LobBuilderSplineFitTable`,
  `LobBuilderBCVelocityBands`, `LobBuilderSplineCoefficients`, and
  `LobBuilderWindProfile` are borrowed without copying and MUST remain valid
  and unmodified until `LobBuilderBuild()` returns.
- **Static Strings:** `LobVersion()` returns a pointer to a static,
  NUL-terminated UTF-8 string valid for the lifetime of the loaded library.
  Callers must never free or mutate it.
- **Null-Pointer Safety:** Passing a `NULL` `pbuilder` to `LobBuilder*`
  setters or `LobBuilderReset` returns `NULL`. Passing a `NULL` input array
  with a valid `pbuilder` does not return `NULL`: `LobBuilderSplineFitTable`,
  `LobBuilderBCVelocityBands`, and `LobBuilderSplineCoefficients` return
  `pbuilder` with its configuration unchanged, while `LobBuilderWindProfile`
  returns `pbuilder` and defers validation to `LobBuilderBuild()` (reporting
  `kLobErrorWindProfileInvalid` or `kLobErrorWindProfileTooLong`).
  `LobBuilderInit`, `LobBuilderDestroy`, `LobBuilderCopy`, and `LobBuilderBuild`
  treat `NULL` arguments as no-ops; `LobContextError(NULL)` returns
  `kLobErrorInternalError`; `LobSolve*` functions return `0` when any required
  pointer is `NULL` or `size == 0`.

## Guidance for Language Bindings and Integrators

- **Check `LobVersion()` at load time.** The Python `ctypes` loader,
  JavaScript/WebAssembly wrapper, and Dart bindings all enforce a SemVer
  ABI epoch check against `LobVersion()` on load (`0.Y.*` pre-1.0,
  `>=X.Y.0, <X+1.0.0` post-1.0) and fail fast on mismatch. Callers
  loading `liblob` dynamically via `dlopen` or other FFI layers should
  enforce the same check.
- **Prefer Tier 1 opaque allocation for FFI.** Allocate `LobBuilder` and
  `LobContext` using `LobBuilderSize()` and `LobContextSize()` on 8-byte
  aligned storage, and inspect build status with `LobContextError()`.
- **Match host C struct ABI for `LobWindPoint` and `LobOutput`.** Use the
  target language's C-layout struct representation (`#[repr(C)]` in Rust,
  `final class ... extends Struct` in Dart `dart:ffi`, `ctypes.Structure` in
  Python) even though both structs are packed with zero internal padding in
  epoch `0.18`, so FFI bindings remain correct across future layout changes.
- **Pin or vendor for OEM deployments.** OEM integrators linking statically or
  shipping a private shared library get compile-time header verification and
  deterministic upgrades across releases.
