// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'dart:typed_data';

import 'api.dart';
import 'backend_stub.dart'
    if (dart.library.ffi) 'backend_ffi.dart'
    if (dart.library.js_interop) 'backend_web.dart'
    as impl;

/// Platform-abstracted backend contract for the `lob` ballistics library.
abstract interface class LobBackend {
  /// Ensures the underlying native or WebAssembly runtime is initialized and
  /// passes ABI version verification.
  Future<void> initialize();

  /// Returns the library version string in `major.minor.patch` format.
  String version();

  /// Allocates and initializes a new builder handle.
  BuilderHandle createBuilder();

  /// Converts minutes of angle (MOA) to milliradians (MIL).
  double moaToMil(double value);

  /// Converts minutes of angle (MOA) to degrees.
  double moaToDeg(double value);

  /// Converts minutes of angle (MOA) to inches per hundred yards (IPHY).
  double moaToIphy(double value);

  /// Converts minutes of angle (MOA) to projected inches at [rangeFt] feet.
  double moaToInch(double value, double rangeFt);

  /// Converts milliradians (MIL) to minutes of angle (MOA).
  double milToMoa(double value);

  /// Converts milliradians (MIL) to degrees.
  double milToDeg(double value);

  /// Converts milliradians (MIL) to inches per hundred yards (IPHY).
  double milToIphy(double value);

  /// Converts milliradians (MIL) to projected inches at [rangeFt] feet.
  double milToInch(double value, double rangeFt);

  /// Converts degrees to minutes of angle (MOA).
  double degToMoa(double value);

  /// Converts degrees to milliradians (MIL).
  double degToMil(double value);

  /// Converts projected inches at [rangeFt] feet to minutes of angle (MOA).
  double inchToMoa(double value, double rangeFt);

  /// Converts projected inches at [rangeFt] feet to milliradians (MIL).
  double inchToMil(double value, double rangeFt);

  /// Converts projected inches at [rangeFt] feet to degrees.
  double inchToDeg(double value, double rangeFt);

  /// Converts joules to foot-pounds.
  double jToFtLbs(double value);

  /// Converts foot-pounds to joules.
  double ftLbsToJ(double value);

  /// Converts meters to yards.
  double mToYd(double value);

  /// Converts yards to feet.
  double ydToFt(double value);

  /// Converts meters to feet.
  double mToFt(double value);

  /// Converts feet to inches.
  double ftToIn(double value);

  /// Converts millimeters to inches.
  double mmToIn(double value);

  /// Converts centimeters to inches.
  double cmToIn(double value);

  /// Converts yards to meters.
  double ydToM(double value);

  /// Converts feet to meters.
  double ftToM(double value);

  /// Converts feet to yards.
  double ftToYd(double value);

  /// Converts inches to millimeters.
  double inToMm(double value);

  /// Converts inches to centimeters.
  double inToCm(double value);

  /// Converts inches to feet.
  double inToFt(double value);

  /// Converts pascals to inches of mercury (inHg).
  double paToInHg(double value);

  /// Converts millibars to inches of mercury (inHg).
  double mbarToInHg(double value);

  /// Converts pounds per square inch (PSI) to inches of mercury (inHg).
  double psiToInHg(double value);

  /// Converts pounds to grains.
  double lbsToGrain(double value);

  /// Converts grams to grains.
  double gToGrain(double value);

  /// Converts kilograms to grains.
  double kgToGrain(double value);

  /// Converts kilograms per square meter to pounds mass per square inch.
  double kgSqMToPmsi(double value);

  /// Converts feet per second to meters per second.
  double fpsToMps(double value);

  /// Converts meters per second to feet per second.
  double mpsToFps(double value);

  /// Converts kilometers per hour to miles per hour.
  double kphToMph(double value);

  /// Converts knots to miles per hour.
  double knToMph(double value);

  /// Converts milliseconds to seconds.
  double msToS(double value);

  /// Converts microseconds to seconds.
  double usToS(double value);

  /// Converts seconds to milliseconds.
  double sToMs(double value);

  /// Converts seconds to microseconds.
  double sToUs(double value);

  /// Converts degrees Celsius to degrees Fahrenheit.
  double degCToDegF(double value);
}

/// Platform-abstracted handle owning an initialized native/WASM `LobBuilder`.
abstract interface class BuilderHandle {
  /// Sets the ballistic coefficient in PSI.
  void ballisticCoefficientPsi(double value);

  /// Sets the reference atmosphere code (`LobAtmosphereReferenceT`).
  void bcAtmosphere(int value);

  /// Sets the drag function code (`LobDragFunctionT`).
  void bcDragFunction(int value);

  /// Sets the projectile diameter in inches.
  void diameterInch(double value);

  /// Sets the projectile meplat diameter in inches.
  void meplatDiameterInch(double value);

  /// Sets the projectile base diameter in inches.
  void baseDiameterInch(double value);

  /// Sets the projectile length in inches.
  void lengthInch(double value);

  /// Sets the projectile nose length in inches.
  void noseLengthInch(double value);

  /// Sets the projectile tail length in inches.
  void tailLengthInch(double value);

  /// Sets the projectile ogive Rt/R ratio.
  void ogiveRtR(double value);

  /// Sets a custom Mach-vs-drag curve table.
  void machVsDragTable(List<double> machs, List<double> drags);

  /// Sets velocity-banded ballistic coefficients (`fps` in ft/s).
  void bcVelocityBands(List<double> fps, List<double> bcs);

  /// Sets 60 precomputed native cubic spline drag coefficients.
  void splineCoefficients(List<double> coefs);

  /// Sets the projectile mass in grains.
  void massGrains(double value);

  /// Sets the initial muzzle velocity in feet per second, finite in `(0, 65535]`.
  void initialVelocityFps(double value);

  /// Sets the optic height above bore in inches.
  void opticHeightInches(double value);

  /// Sets the lateral optic offset from bore in inches.
  void opticLateralOffsetInches(double value);

  /// Sets the barrel twist rate in inches per turn.
  void twistInchesPerTurn(double value);

  /// Sets the portable zero elevation angle in MOA.
  void zeroAngleMoa(double value);

  /// Sets the portable zero azimuth angle in MOA.
  void zeroAzimuthMoa(double value);

  /// Sets the zero distance in yards.
  void zeroDistanceYds(double value);

  /// Sets the zero impact height offset in inches.
  void zeroImpactHeightInches(double value);

  /// Sets the altitude of the firing site in feet.
  void altitudeOfFiringSiteFt(double value);

  /// Sets the barometric air pressure in inHg.
  void airPressureInHg(double value);

  /// Sets the barometer altitude in feet.
  void altitudeOfBarometerFt(double value);

  /// Sets the air temperature in degrees Fahrenheit.
  void temperatureDegF(double value);

  /// Sets the thermometer altitude in feet.
  void altitudeOfThermometerFt(double value);

  /// Sets the relative humidity in percent (`0..100`).
  void relativeHumidityPercent(double value);

  /// Sets the wind heading via a clock angle code (`1..12`).
  void windHeadingClock(int value);

  /// Sets the wind heading in degrees.
  void windHeadingDeg(double value);

  /// Sets the wind origin (direction air blows from) via a clock angle code.
  void windOriginClock(int value);

  /// Sets the wind origin (direction air blows from) in degrees.
  void windOriginDeg(double value);

  /// Sets the uniform wind speed in feet per second.
  void windSpeedFps(double value);

  /// Sets the uniform wind speed in miles per hour.
  void windSpeedMph(double value);

  /// Sets a downrange wind profile (originDeg = direction air blows from).
  void windProfile(List<WindPoint> points);

  /// Sets a downrange wind profile interpreting originDeg as heading (toward).
  void windProfileHeading(List<WindPoint> points);

  /// Sets the Hellmann wind shear exponent.
  void windShearExponent(double value);

  /// Sets the target azimuth bearing in degrees.
  void azimuthDeg(double value);

  /// Sets the firing site latitude in degrees.
  void latitudeDeg(double value);

  /// Sets the target range inclination angle in degrees.
  void rangeAngleDeg(double value);

  /// Sets the solver minimum speed threshold in fps (`uint16_t`).
  void minimumSpeed(int value);

  /// Sets the solver minimum energy threshold in ft-lbs (`uint16_t`).
  void minimumEnergy(int value);

  /// Sets the solver maximum time of flight in seconds.
  void maximumTime(double value);

  /// Sets the solver spatial step size in inches (`uint16_t`).
  void stepSize(int value);

  /// Resets the builder to its default state and releases retained buffers.
  void reset();

  /// Builds an immutable solver context.
  ///
  /// Throws a [LobError] if configuration validation fails in the library.
  ContextHandle build();

  /// Releases all resources owned by this handle.
  ///
  /// Idempotent; subsequent calls to other methods throw [StateError].
  void dispose();
}

/// Platform-abstracted handle owning an immutable native/WASM `LobContext`.
abstract interface class ContextHandle {
  /// Solves forward trajectory rows for ascending whole-foot [rangesFt].
  List<ForwardRow> solve(List<int> rangesFt, {required bool elr});

  /// Solves inverse sight-adjustment rows for ascending whole-foot [rangesFt].
  List<InverseRow> solveInverse(List<int> rangesFt, {required bool elr});

  /// Firing-site speed of sound in fps stored in this context.
  double get speedOfSoundFps;

  /// Firing-site air density in lb/ft^3 derived from this context.
  double get airDensityLbsPerCuFt;

  /// Firing-site gravity magnitude in ft/s^2 stored in this context.
  double get gravityFpsSq;

  /// Computed bore elevation zero angle in MOA.
  double get zeroAngleMoa;

  /// Computed bore azimuth zero angle in MOA.
  double get zeroAzimuthMoa;

  /// Computed gyroscopic stability factor (Sg), or NaN if unset.
  double get stabilityFactor;

  /// Computed Litz aerodynamic jump in MOA (0.0 if no crosswind/spin).
  double get aerodynamicJumpMoa;

  /// Owned copy of the 60 pre-scaled lob-native drag spline coefficients.
  Float32List splineCoefficients();

  /// Releases the underlying context buffer.
  ///
  /// Idempotent; subsequent calls to [solve] or [solveInverse] throw
  /// [StateError].
  void dispose();
}

/// Active platform [LobBackend] implementation.
LobBackend get lobBackend => impl.backend;

// This file is part of lob.
//
// lob is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// lob is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// lob. If not, see <https://www.gnu.org/licenses/>.
