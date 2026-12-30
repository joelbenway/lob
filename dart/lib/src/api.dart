// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'dart:typed_data';

import 'backend.dart';
import 'validation.dart';

// @defgroup api_dart Dart & Flutter API (lob)
// @brief Typed Dart & Flutter bindings over the C ABI (native dart:ffi) and
// embedded standalone WebAssembly (Web) with fluent Builder, Context, value
// objects, and unit conversions.
// @see @ref okf_point_mass_model
// @see @ref okf_builder_pattern
// @see @ref okf_solver_context
// @{

/// Initializes the `lob` runtime backend.
///
/// Required once (and awaited) before calling any `lob` API on Web. On native
/// platforms, this performs the ABI version check synchronously and returns a
/// completed [Future]. Calling [initializeLob] multiple times is idempotent.
Future<void> initializeLob() => lobBackend.initialize();

/// Returns the underlying `lob` library version string in `major.minor.patch`
/// format.
String version() => lobBackend.version();

/// Standard drag functions accepted by `Builder.bcDragFunction`.
enum DragFunction {
  /// G1 standard drag function.
  g1(1),

  /// G2 standard drag function.
  g2(2),

  /// G5 standard drag function.
  g5(5),

  /// G6 standard drag function.
  g6(6),

  /// G7 standard drag function.
  g7(7),

  /// G8 standard drag function.
  g8(8);

  const DragFunction(this.value);

  /// Underlying C ABI `LobDragFunctionT` integer value.
  final int value;
}

/// Reference atmospheric models accepted by `Builder.bcAtmosphere`.
enum Atmosphere {
  /// Army Standard Metro atmosphere.
  armyStandardMetro(0),

  /// International Civil Aviation Organization (ICAO) standard atmosphere.
  icao(1);

  const Atmosphere(this.value);

  /// Underlying C ABI `LobAtmosphereReferenceT` integer value.
  final int value;
}

/// Clock-face wind direction positions (`1` = 1 o'clock .. `12` = 12 o'clock).
///
/// For heading setters (`windHeadingClock`), `xii` (12 o'clock) is a pure
/// tailwind and `vi` (6 o'clock) is a pure headwind. For origin setters
/// (`windOriginClock`), the mapping is reversed (`xii` = headwind,
/// `vi` = tailwind).
enum ClockAngle {
  /// 1 o'clock.
  i(1),

  /// 2 o'clock.
  ii(2),

  /// 3 o'clock.
  iii(3),

  /// 4 o'clock.
  iv(4),

  /// 5 o'clock.
  v(5),

  /// 6 o'clock (pure headwind for heading setters; tailwind for origin).
  vi(6),

  /// 7 o'clock.
  vii(7),

  /// 8 o'clock.
  viii(8),

  /// 9 o'clock.
  ix(9),

  /// 10 o'clock.
  x(10),

  /// 11 o'clock.
  xi(11),

  /// 12 o'clock (pure tailwind for heading setters; headwind for origin).
  xii(12);

  const ClockAngle(this.value);

  /// Underlying C ABI `LobClockAngleT` integer value (`1..12`).
  final int value;

  /// Returns the [ClockAngle] corresponding to an integer [hour] in `1..12`.
  ///
  /// Throws a [RangeError] if [hour] is outside `1..12`.
  static ClockAngle fromHour(int hour) {
    if (hour < 1 || hour > 12) {
      throw RangeError.range(hour, 1, 12, 'hour');
    }
    return values[hour - 1];
  }
}

/// Known error codes returned by the native `lob` builder (`LobErrorT`).
enum LobErrorCode {
  /// No error (`kLobErrorNone`).
  none(0, 'None'),

  /// Air pressure out of range (`kLobErrorAirPressureOOR`).
  airPressureOor(1, 'AirPressureOOR'),

  /// Altitude of barometer out of range (`kLobErrorAltitudeOfBarometerOOR`).
  altitudeOfBarometerOor(2, 'AltitudeOfBarometerOOR'),

  /// Altitude of firing site out of range (`kLobErrorAltitudeOfFiringSiteOOR`).
  altitudeOfFiringSiteOor(3, 'AltitudeOfFiringSiteOOR'),

  /// Altitude of thermometer out of range (`kLobErrorAltitudeOfThermometerOOR`).
  altitudeOfThermometerOor(4, 'AltitudeOfThermometerOOR'),

  /// Azimuth out of range (`kLobErrorAzimuthOOR`).
  azimuthOor(5, 'AzimuthOOR'),

  /// Ballistic coefficient out of range (`kLobErrorBallisticCoefficientOOR`).
  ballisticCoefficientOor(6, 'BallisticCoefficientOOR'),

  /// Ballistic coefficient required (`kLobErrorBallisticCoefficientRequired`).
  ballisticCoefficientRequired(7, 'BallisticCoefficientRequired'),

  /// Base diameter out of range (`kLobErrorBaseDiameterOOR`).
  baseDiameterOor(8, 'BaseDiameterOOR'),

  /// BC velocity bands invalid (`kLobErrorBcBandsInvalid`).
  bcBandsInvalid(9, 'BcBandsInvalid'),

  /// BC velocity bands not monotonic (`kLobErrorBcBandsNotMonotonic`).
  bcBandsNotMonotonic(10, 'BcBandsNotMonotonic'),

  /// BC velocity bands too short (`kLobErrorBcBandsTooShort`).
  bcBandsTooShort(11, 'BcBandsTooShort'),

  /// Projectile diameter out of range (`kLobErrorDiameterOOR`).
  diameterOor(12, 'DiameterOOR'),

  /// Relative humidity out of range (`kLobErrorHumidityOOR`).
  humidityOor(13, 'HumidityOOR'),

  /// Initial velocity required (`kLobErrorInitialVelocityRequired`).
  initialVelocityRequired(14, 'InitialVelocityRequired'),

  /// Internal solver error (`kLobErrorInternalError`).
  internalError(15, 'InternalError'),

  /// Latitude out of range (`kLobErrorLatitudeOOR`).
  latitudeOor(16, 'LatitudeOOR'),

  /// Launch angle or zero specification required (`kLobErrorLaunchAngleRequired`).
  launchAngleRequired(17, 'LaunchAngleRequired'),

  /// Projectile length out of range (`kLobErrorLengthOOR`).
  lengthOor(18, 'LengthOOR'),

  /// Mach-vs-drag table invalid (`kLobErrorMachDragTableInvalid`).
  machDragTableInvalid(19, 'MachDragTableInvalid'),

  /// Mach-vs-drag table not monotonic (`kLobErrorMachDragTableNotMonotonic`).
  machDragTableNotMonotonic(20, 'MachDragTableNotMonotonic'),

  /// Mach-vs-drag table too short (`kLobErrorMachDragTableTooShort`).
  machDragTableTooShort(21, 'MachDragTableTooShort'),

  /// Projectile mass out of range (`kLobErrorMassOOR`).
  massOor(22, 'MassOOR'),

  /// Maximum time of flight out of range (`kLobErrorMaximumTimeOOR`).
  maximumTimeOor(23, 'MaximumTimeOOR'),

  /// Meplat diameter out of range (`kLobErrorMeplatDiameterOOR`).
  meplatDiameterOor(24, 'MeplatDiameterOOR'),

  /// Nose length out of range (`kLobErrorNoseLengthOOR`).
  noseLengthOor(25, 'NoseLengthOOR'),

  /// Context not yet formed (`kLobErrorNotFormed`).
  notFormed(26, 'NotFormed'),

  /// Ogive Rt/R ratio out of range (`kLobErrorOgiveRtROOR`).
  ogiveRtROor(27, 'OgiveRtROOR'),

  /// Range inclination angle out of range (`kLobErrorRangeAngleOOR`).
  rangeAngleOor(28, 'RangeAngleOOR'),

  /// Spline coefficients invalid (`kLobErrorSplineCoefsInvalid`).
  splineCoefsInvalid(29, 'SplineCoefsInvalid'),

  /// Tail length out of range (`kLobErrorTailLengthOOR`).
  tailLengthOor(30, 'TailLengthOOR'),

  /// Wind heading out of range (`kLobErrorWindHeadingOOR`).
  windHeadingOor(31, 'WindHeadingOOR'),

  /// Wind profile invalid (`kLobErrorWindProfileInvalid`).
  windProfileInvalid(32, 'WindProfileInvalid'),

  /// Wind profile ranges not monotonic (`kLobErrorWindProfileNotMonotonic`).
  windProfileNotMonotonic(33, 'WindProfileNotMonotonic'),

  /// Wind profile exceeds maximum point count (`kLobErrorWindProfileTooLong`).
  windProfileTooLong(34, 'WindProfileTooLong'),

  /// Zero angle out of range (`kLobErrorZeroAngleOOR`).
  zeroAngleOor(35, 'ZeroAngleOOR'),

  /// Zero distance out of range (`kLobErrorZeroDistanceOOR`).
  zeroDistanceOor(36, 'ZeroDistanceOOR'),

  /// Zero distance unreachable (`kLobErrorZeroUnreachable`).
  zeroUnreachable(37, 'ZeroUnreachable');

  const LobErrorCode(this.code, this.cName);

  /// Underlying C ABI `LobErrorT` numeric value.
  final int code;

  /// Canonical C enum suffix (e.g., `'AirPressureOOR'`).
  final String cName;

  /// Returns the matching [LobErrorCode] for [code], or `null` if unknown.
  static LobErrorCode? fromCode(int code) {
    for (final value in values) {
      if (value.code == code) {
        return value;
      }
    }
    return null;
  }
}

/// Exception thrown when the native `lob` builder rejects configuration inputs.
///
/// Tolerates unknown future ABI error codes cleanly: [errorCode] returns
/// `null` and [name] returns `'UnknownError'`.
final class LobError implements Exception {
  /// Creates a [LobError] from a C ABI [code].
  LobError(this.code) : _errorCode = LobErrorCode.fromCode(code);

  /// Numeric C ABI error code.
  final int code;

  // @cond INTERNAL
  final LobErrorCode? _errorCode;
  // @endcond

  /// Matching [LobErrorCode], or `null` if [code] is unrecognized.
  LobErrorCode? get errorCode => _errorCode;

  /// Human-readable error name, or `'UnknownError'` for unrecognized codes.
  String get name => _errorCode?.cName ?? 'UnknownError';

  /// Formatted error message (`'lob: <name> (code <code>)'`).
  String get message => 'lob: $name (code $code)';

  @override
  String toString() => 'LobError: $message';
}

/// Single row of a forward-trajectory firing solution.
final class ForwardRow {
  /// Creates an immutable [ForwardRow].
  const ForwardRow({
    required this.rangeFt,
    required this.rangeYds,
    required this.velocityFps,
    required this.energyFtLbs,
    required this.elevationInch,
    required this.deflectionInch,
    required this.timeOfFlightSec,
    required this.mach,
  });

  /// Downrange distance in whole feet.
  final int rangeFt;

  /// Downrange distance in yards.
  final double rangeYds;

  /// Projectile velocity in feet per second.
  final double velocityFps;

  /// Projectile kinetic energy in foot-pounds.
  final int energyFtLbs;

  /// Vertical elevation relative to line of sight in inches.
  final double elevationInch;

  /// Horizontal windage deflection relative to line of sight in inches.
  final double deflectionInch;

  /// Time of flight in seconds.
  final double timeOfFlightSec;

  /// Mach number computed binding-side as velocity / firing-site speedOfSoundFps.
  final double mach;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is ForwardRow &&
          rangeFt == other.rangeFt &&
          rangeYds == other.rangeYds &&
          velocityFps == other.velocityFps &&
          energyFtLbs == other.energyFtLbs &&
          elevationInch == other.elevationInch &&
          deflectionInch == other.deflectionInch &&
          timeOfFlightSec == other.timeOfFlightSec &&
          mach == other.mach;

  @override
  int get hashCode => Object.hash(
    rangeFt,
    rangeYds,
    velocityFps,
    energyFtLbs,
    elevationInch,
    deflectionInch,
    timeOfFlightSec,
    mach,
  );

  @override
  String toString() =>
      'ForwardRow('
      'rangeFt: $rangeFt, '
      'rangeYds: $rangeYds, '
      'velocityFps: $velocityFps, '
      'energyFtLbs: $energyFtLbs, '
      'elevationInch: $elevationInch, '
      'deflectionInch: $deflectionInch, '
      'timeOfFlightSec: $timeOfFlightSec, '
      'mach: $mach'
      ')';
}

/// Single row of an inverse-trajectory firing solution.
final class InverseRow {
  /// Creates an immutable [InverseRow].
  const InverseRow({
    required this.rangeFt,
    required this.rangeYds,
    required this.velocityFps,
    required this.energyFtLbs,
    required this.elevationMoa,
    required this.deflectionMoa,
    required this.timeOfFlightSec,
    required this.mach,
  });

  /// Downrange distance in whole feet.
  final int rangeFt;

  /// Downrange distance in yards.
  final double rangeYds;

  /// Projectile velocity in feet per second.
  final double velocityFps;

  /// Projectile kinetic energy in foot-pounds.
  final int energyFtLbs;

  /// Elevation sight adjustment in minutes of angle (MOA).
  final double elevationMoa;

  /// Windage sight adjustment in minutes of angle (MOA).
  final double deflectionMoa;

  /// Time of flight in seconds.
  final double timeOfFlightSec;

  /// Mach number computed binding-side as velocity / firing-site speedOfSoundFps.
  final double mach;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is InverseRow &&
          rangeFt == other.rangeFt &&
          rangeYds == other.rangeYds &&
          velocityFps == other.velocityFps &&
          energyFtLbs == other.energyFtLbs &&
          elevationMoa == other.elevationMoa &&
          deflectionMoa == other.deflectionMoa &&
          timeOfFlightSec == other.timeOfFlightSec &&
          mach == other.mach;

  @override
  int get hashCode => Object.hash(
    rangeFt,
    rangeYds,
    velocityFps,
    energyFtLbs,
    elevationMoa,
    deflectionMoa,
    timeOfFlightSec,
    mach,
  );

  @override
  String toString() =>
      'InverseRow('
      'rangeFt: $rangeFt, '
      'rangeYds: $rangeYds, '
      'velocityFps: $velocityFps, '
      'energyFtLbs: $energyFtLbs, '
      'elevationMoa: $elevationMoa, '
      'deflectionMoa: $deflectionMoa, '
      'timeOfFlightSec: $timeOfFlightSec, '
      'mach: $mach'
      ')';
}

/// Downrange wind profile measurement point.
final class WindPoint {
  /// Creates an immutable [WindPoint].
  ///
  /// When [heightFt] is `null`, the measurement is treated as taken at the
  /// fixed 1-ft reference height.
  const WindPoint({
    required this.rangeFt,
    required this.originDeg,
    required this.speedMph,
    this.heightFt,
  });

  /// Downrange position in feet.
  final double rangeFt;

  /// Wind origin (direction air blows from) in degrees (`0` = headwind, `90` = right-to-left, `180` = tailwind, `270` = left-to-right).
  final double originDeg;

  /// Wind speed in miles per hour.
  final double speedMph;

  /// Optional measurement height above ground in feet.
  final double? heightFt;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is WindPoint &&
          rangeFt == other.rangeFt &&
          originDeg == other.originDeg &&
          speedMph == other.speedMph &&
          heightFt == other.heightFt;

  @override
  int get hashCode => Object.hash(rangeFt, originDeg, speedMph, heightFt);

  @override
  String toString() =>
      'WindPoint('
      'rangeFt: $rangeFt, '
      'originDeg: $originDeg, '
      'speedMph: $speedMph, '
      'heightFt: $heightFt'
      ')';
}

/// Fluent configuration builder for compiling an immutable ballistic [Context].
///
/// Call [dispose] when finished to release native or WebAssembly memory
/// deterministically (a finalizer provides a fallback safety net on garbage
/// collection).
final class Builder {
  /// Creates a new [Builder] initialized to library defaults.
  Builder() : _handle = lobBackend.createBuilder();

  // @cond INTERNAL
  final BuilderHandle _handle;
  bool _disposed = false;

  void _ensureNotDisposed() {
    if (_disposed) {
      throw StateError('Builder has been disposed');
    }
  }

  Builder _setFloat(double value, void Function(double) setter) {
    _ensureNotDisposed();
    setter(requireFiniteDouble(value, 'value'));
    return this;
  }

  Builder _setUint16(int value, void Function(int) setter) {
    _ensureNotDisposed();
    setter(requireUint16(value, 'value'));
    return this;
  }

  Builder _setEnum(int value, void Function(int) setter) {
    _ensureNotDisposed();
    setter(value);
    return this;
  }

  Builder _setFloatPairTable(
    Iterable<num> xs,
    Iterable<num> ys,
    String xName,
    String yName,
    void Function(List<double>, List<double>) setter,
  ) {
    _ensureNotDisposed();
    final xVals = validateFloatList(xs, xName);
    final yVals = validateFloatList(ys, yName);
    requireEqualLength(xVals, yVals, xName, yName);
    setter(xVals, yVals);
    return this;
  }
  // @endcond

  /// Sets the projectile ballistic coefficient in PSI.
  Builder ballisticCoefficientPsi(double value) =>
      _setFloat(value, _handle.ballisticCoefficientPsi);

  /// Sets the reference atmosphere for the ballistic coefficient.
  Builder bcAtmosphere(Atmosphere value) =>
      _setEnum(value.value, _handle.bcAtmosphere);

  /// Sets the standard drag function for the ballistic coefficient.
  Builder bcDragFunction(DragFunction value) =>
      _setEnum(value.value, _handle.bcDragFunction);

  /// Sets the projectile diameter in inches.
  Builder diameterInch(double value) => _setFloat(value, _handle.diameterInch);

  /// Sets the projectile meplat diameter in inches.
  Builder meplatDiameterInch(double value) =>
      _setFloat(value, _handle.meplatDiameterInch);

  /// Sets the projectile base diameter in inches.
  Builder baseDiameterInch(double value) =>
      _setFloat(value, _handle.baseDiameterInch);

  /// Sets the projectile total length in inches.
  Builder lengthInch(double value) => _setFloat(value, _handle.lengthInch);

  /// Sets the projectile nose length in inches.
  Builder noseLengthInch(double value) =>
      _setFloat(value, _handle.noseLengthInch);

  /// Sets the projectile boat-tail length in inches.
  Builder tailLengthInch(double value) =>
      _setFloat(value, _handle.tailLengthInch);

  /// Sets the projectile ogive Rt/R ratio.
  Builder ogiveRtR(double value) => _setFloat(value, _handle.ogiveRtR);

  /// Loads a custom Mach-vs-drag coefficient curve table.
  Builder machVsDragTable(Iterable<num> machs, Iterable<num> drags) =>
      _setFloatPairTable(
        machs,
        drags,
        'machs',
        'drags',
        _handle.machVsDragTable,
      );

  /// Loads stepped ballistic coefficients across velocity thresholds (`fps`).
  Builder bcVelocityBands(Iterable<num> fps, Iterable<num> bcs) =>
      _setFloatPairTable(fps, bcs, 'fps', 'bcs', _handle.bcVelocityBands);

  /// Loads 60 precomputed cubic Hermite spline drag coefficients.
  Builder splineCoefficients(Iterable<num> coefs) {
    _ensureNotDisposed();
    final vals = validateFloatList(coefs, 'coefs');
    if (vals.length != splineCoefCount) {
      throw ArgumentError.value(
        vals.length,
        'coefs',
        'must have length $splineCoefCount',
      );
    }
    _handle.splineCoefficients(vals);
    return this;
  }

  /// Sets the projectile mass in grains.
  Builder massGrains(double value) => _setFloat(value, _handle.massGrains);

  /// Sets the initial muzzle velocity in feet per second, finite in `(0, 65535]`.
  Builder initialVelocityFps(double value) =>
      _setFloat(value, _handle.initialVelocityFps);

  /// Sets the optic height above bore centerline in inches.
  Builder opticHeightInches(double value) =>
      _setFloat(value, _handle.opticHeightInches);

  /// Sets the lateral optic offset from bore centerline in inches.
  Builder opticLateralOffsetInches(double value) =>
      _setFloat(value, _handle.opticLateralOffsetInches);

  /// Sets the barrel rifling twist rate in inches per turn.
  Builder twistInchesPerTurn(double value) =>
      _setFloat(value, _handle.twistInchesPerTurn);

  /// Sets the bore elevation angle relative to sight line in MOA.
  Builder zeroAngleMoa(double value) => _setFloat(value, _handle.zeroAngleMoa);

  /// Sets the bore azimuth angle relative to sight line in MOA.
  Builder zeroAzimuthMoa(double value) =>
      _setFloat(value, _handle.zeroAzimuthMoa);

  /// Sets the zero distance in yards.
  Builder zeroDistanceYds(double value) =>
      _setFloat(value, _handle.zeroDistanceYds);

  /// Sets the vertical impact offset at zero distance in inches.
  Builder zeroImpactHeightInches(double value) =>
      _setFloat(value, _handle.zeroImpactHeightInches);

  /// Sets the firing site altitude above sea level in feet.
  Builder altitudeOfFiringSiteFt(double value) =>
      _setFloat(value, _handle.altitudeOfFiringSiteFt);

  /// Sets the barometric air pressure in inches of mercury (inHg).
  Builder airPressureInHg(double value) =>
      _setFloat(value, _handle.airPressureInHg);

  /// Sets the barometer station altitude in feet.
  Builder altitudeOfBarometerFt(double value) =>
      _setFloat(value, _handle.altitudeOfBarometerFt);

  /// Sets the ambient air temperature in degrees Fahrenheit.
  Builder temperatureDegF(double value) =>
      _setFloat(value, _handle.temperatureDegF);

  /// Sets the thermometer station altitude in feet.
  Builder altitudeOfThermometerFt(double value) =>
      _setFloat(value, _handle.altitudeOfThermometerFt);

  /// Sets the ambient relative humidity in percent (`0..100`).
  Builder relativeHumidityPercent(double value) =>
      _setFloat(value, _handle.relativeHumidityPercent);

  /// Sets the wind direction as a clock-face position (`i`..`xii`).
  Builder windHeadingClock(ClockAngle value) =>
      _setEnum(value.value, _handle.windHeadingClock);

  /// Sets the wind direction in degrees clockwise from line of fire.
  Builder windHeadingDeg(double value) =>
      _setFloat(value, _handle.windHeadingDeg);

  /// Sets the wind origin (direction air blows from) as a clock-face position
  /// (`xii` = headwind, `vi` = tailwind, `iii` = right-to-left crosswind,
  /// `ix` = left-to-right crosswind).
  Builder windOriginClock(ClockAngle value) =>
      _setEnum(value.value, _handle.windOriginClock);

  /// Sets the wind origin (direction air blows from) in degrees (-360..360).
  Builder windOriginDeg(double value) =>
      _setFloat(value, _handle.windOriginDeg);

  /// Sets the uniform wind speed in feet per second.
  Builder windSpeedFps(double value) => _setFloat(value, _handle.windSpeedFps);

  /// Sets the uniform wind speed in miles per hour.
  Builder windSpeedMph(double value) => _setFloat(value, _handle.windSpeedMph);

  List<WindPoint> _validateWindProfile(Iterable<WindPoint> points) {
    final validated = <WindPoint>[];
    var index = 0;
    for (final point in points) {
      final rangeFt = requireFiniteDouble(
        point.rangeFt,
        'points[$index].rangeFt',
      );
      final originDeg = requireFiniteDouble(
        point.originDeg,
        'points[$index].originDeg',
      );
      final speedMph = requireFiniteDouble(
        point.speedMph,
        'points[$index].speedMph',
      );
      final rawHeight = point.heightFt;
      final heightFt = rawHeight == null
          ? null
          : requireFiniteDouble(rawHeight, 'points[$index].heightFt');
      validated.add(
        WindPoint(
          rangeFt: rangeFt,
          originDeg: originDeg,
          speedMph: speedMph,
          heightFt: heightFt,
        ),
      );
      index++;
    }
    return validated;
  }

  /// Configures a downrange piecewise wind profile (originDeg = from).
  Builder windProfile(Iterable<WindPoint> points) {
    _ensureNotDisposed();
    _handle.windProfile(_validateWindProfile(points));
    return this;
  }

  /// Sets the Hellmann wind shear power-law exponent.
  Builder windShearExponent(double value) =>
      _setFloat(value, _handle.windShearExponent);

  /// Sets the firing azimuth bearing in degrees clockwise from True North.
  Builder azimuthDeg(double value) => _setFloat(value, _handle.azimuthDeg);

  /// Sets the firing site latitude in degrees.
  Builder latitudeDeg(double value) => _setFloat(value, _handle.latitudeDeg);

  /// Sets the target range inclination angle in degrees.
  Builder rangeAngleDeg(double value) =>
      _setFloat(value, _handle.rangeAngleDeg);

  /// Sets the solver minimum velocity cutoff in feet per second (`0..65535`).
  Builder minimumSpeed(int value) => _setUint16(value, _handle.minimumSpeed);

  /// Sets the solver minimum kinetic energy cutoff in ft-lbs (`0..65535`).
  Builder minimumEnergy(int value) => _setUint16(value, _handle.minimumEnergy);

  /// Sets the solver maximum time of flight in seconds.
  Builder maximumTime(double value) => _setFloat(value, _handle.maximumTime);

  /// Sets the numerical solver spatial step size in inches (`0..65535`).
  Builder stepSize(int value) => _setUint16(value, _handle.stepSize);

  /// Resets all builder options to defaults and releases retained buffers.
  Builder reset() {
    _ensureNotDisposed();
    _handle.reset();
    return this;
  }

  /// Validates the configuration and builds an immutable solver [Context].
  ///
  /// Throws a [LobError] if the native library rejects the configuration.
  Context build() {
    _ensureNotDisposed();
    return Context._(_handle.build());
  }

  /// Releases all resources owned by this builder.
  ///
  /// Idempotent; calling any other method after disposal throws [StateError].
  void dispose() {
    if (_disposed) {
      return;
    }
    _disposed = true;
    _handle.dispose();
  }
}

/// Immutable ballistic solver context produced by [Builder.build].
///
/// Call [dispose] when finished to release native or WebAssembly memory
/// deterministically (a finalizer provides a fallback safety net on garbage
/// collection).
final class Context {
  // @cond INTERNAL
  Context._(this._handle);

  final ContextHandle _handle;
  bool _disposed = false;

  void _ensureNotDisposed() {
    if (_disposed) {
      throw StateError('Context has been disposed');
    }
  }

  List<ForwardRow> _solveForward(
    Iterable<num> ranges, {
    required bool yards,
    required bool elr,
  }) {
    _ensureNotDisposed();
    final feet = rangesToFeet(ranges, yards: yards);
    if (feet.isEmpty) {
      return const [];
    }
    return _handle.solve(feet, elr: elr);
  }

  List<InverseRow> _solveInverse(
    Iterable<num> ranges, {
    required bool yards,
    required bool elr,
  }) {
    _ensureNotDisposed();
    final feet = rangesToFeet(ranges, yards: yards);
    if (feet.isEmpty) {
      return const [];
    }
    return _handle.solveInverse(feet, elr: elr);
  }
  // @endcond

  /// Solves forward trajectory rows at ascending whole-foot [rangesFt].
  List<ForwardRow> solveFt(Iterable<int> rangesFt) =>
      _solveForward(rangesFt, yards: false, elr: false);

  /// Solves forward trajectory rows at ascending distances [rangesYds] in yards.
  List<ForwardRow> solveYds(Iterable<num> rangesYds) =>
      _solveForward(rangesYds, yards: true, elr: false);

  /// Solves ELR forward trajectory rows with lapse-scaled air at [rangesFt]
  /// feet.
  List<ForwardRow> solveElrFt(Iterable<int> rangesFt) =>
      _solveForward(rangesFt, yards: false, elr: true);

  /// Solves ELR forward trajectory rows with lapse-scaled air at [rangesYds]
  /// yards.
  List<ForwardRow> solveElrYds(Iterable<num> rangesYds) =>
      _solveForward(rangesYds, yards: true, elr: true);

  /// Solves inverse sight-adjustment rows at ascending whole-foot [rangesFt].
  List<InverseRow> solveInverseFt(Iterable<int> rangesFt) =>
      _solveInverse(rangesFt, yards: false, elr: false);

  /// Solves inverse sight-adjustment rows at ascending distances [rangesYds] in
  /// yards.
  List<InverseRow> solveInverseYds(Iterable<num> rangesYds) =>
      _solveInverse(rangesYds, yards: true, elr: false);

  /// Solves ELR inverse sight-adjustment rows at [rangesFt] feet.
  List<InverseRow> solveInverseElrFt(Iterable<int> rangesFt) =>
      _solveInverse(rangesFt, yards: false, elr: true);

  /// Solves ELR inverse sight-adjustment rows at [rangesYds] yards.
  List<InverseRow> solveInverseElrYds(Iterable<num> rangesYds) =>
      _solveInverse(rangesYds, yards: true, elr: true);

  /// Firing-site speed of sound in fps stored in this context.
  double get speedOfSoundFps {
    _ensureNotDisposed();
    return _handle.speedOfSoundFps;
  }

  /// Firing-site air density in lb/ft^3 derived from this context.
  double get airDensityLbsPerCuFt {
    _ensureNotDisposed();
    return _handle.airDensityLbsPerCuFt;
  }

  /// Firing-site gravity magnitude in ft/s^2 stored in this context.
  double get gravityFpsSq {
    _ensureNotDisposed();
    return _handle.gravityFpsSq;
  }

  /// Computed bore elevation zero angle in MOA.
  double get zeroAngleMoa {
    _ensureNotDisposed();
    return _handle.zeroAngleMoa;
  }

  /// Computed bore azimuth zero angle in MOA.
  double get zeroAzimuthMoa {
    _ensureNotDisposed();
    return _handle.zeroAzimuthMoa;
  }

  /// Computed Miller/Boatright gyroscopic stability factor (Sg), or NaN if
  /// unset.
  double get stabilityFactor {
    _ensureNotDisposed();
    return _handle.stabilityFactor;
  }

  /// Computed Boatright or Litz aerodynamic jump in MOA (0.0 if no
  /// crosswind/spin).
  double get aerodynamicJumpMoa {
    _ensureNotDisposed();
    return _handle.aerodynamicJumpMoa;
  }

  /// Returns an owned copy of the 60 pre-scaled lob-native drag spline
  /// coefficients (BC and atmosphere reference are baked in).
  Float32List splineCoefficients() {
    _ensureNotDisposed();
    return _handle.splineCoefficients();
  }

  /// Releases the underlying solver context memory.
  ///
  /// Idempotent; calling any solve method after disposal throws [StateError].
  void dispose() {
    if (_disposed) {
      return;
    }
    _disposed = true;
    _handle.dispose();
  }
}

// @}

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
