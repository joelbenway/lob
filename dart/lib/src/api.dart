// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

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
/// `xii` (12 o'clock) is a pure tailwind; `vi` (6 o'clock) is a pure headwind.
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

  /// 6 o'clock (pure headwind).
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

  /// 12 o'clock (pure tailwind).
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
  LobError(this.code)
    : _errorCode = LobErrorCode.fromCode(code),
      name = LobErrorCode.fromCode(code)?.cName ?? 'UnknownError';

  /// Numeric C ABI error code.
  final int code;

  final LobErrorCode? _errorCode;

  /// Human-readable error name, or `'UnknownError'` for unrecognized codes.
  final String name;

  /// Matching [LobErrorCode], or `null` if [code] is unrecognized.
  LobErrorCode? get errorCode => _errorCode;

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
  });

  /// Downrange distance in whole feet.
  final int rangeFt;

  /// Downrange distance in yards.
  final double rangeYds;

  /// Projectile velocity in feet per second.
  final int velocityFps;

  /// Projectile kinetic energy in foot-pounds.
  final int energyFtLbs;

  /// Vertical elevation relative to line of sight in inches.
  final double elevationInch;

  /// Horizontal windage deflection relative to line of sight in inches.
  final double deflectionInch;

  /// Time of flight in seconds.
  final double timeOfFlightSec;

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
          timeOfFlightSec == other.timeOfFlightSec;

  @override
  int get hashCode => Object.hash(
    rangeFt,
    rangeYds,
    velocityFps,
    energyFtLbs,
    elevationInch,
    deflectionInch,
    timeOfFlightSec,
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
      'timeOfFlightSec: $timeOfFlightSec'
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
  });

  /// Downrange distance in whole feet.
  final int rangeFt;

  /// Downrange distance in yards.
  final double rangeYds;

  /// Projectile velocity in feet per second.
  final int velocityFps;

  /// Projectile kinetic energy in foot-pounds.
  final int energyFtLbs;

  /// Elevation sight adjustment in minutes of angle (MOA).
  final double elevationMoa;

  /// Windage sight adjustment in minutes of angle (MOA).
  final double deflectionMoa;

  /// Time of flight in seconds.
  final double timeOfFlightSec;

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
          timeOfFlightSec == other.timeOfFlightSec;

  @override
  int get hashCode => Object.hash(
    rangeFt,
    rangeYds,
    velocityFps,
    energyFtLbs,
    elevationMoa,
    deflectionMoa,
    timeOfFlightSec,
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
      'timeOfFlightSec: $timeOfFlightSec'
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
    required this.headingDeg,
    required this.speedMph,
    this.heightFt,
  });

  /// Downrange position in feet.
  final double rangeFt;

  /// Wind heading in degrees (`0` = tailwind, `180` = headwind).
  final double headingDeg;

  /// Wind speed in miles per hour.
  final double speedMph;

  /// Optional measurement height above ground in feet.
  final double? heightFt;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is WindPoint &&
          rangeFt == other.rangeFt &&
          headingDeg == other.headingDeg &&
          speedMph == other.speedMph &&
          heightFt == other.heightFt;

  @override
  int get hashCode => Object.hash(rangeFt, headingDeg, speedMph, heightFt);

  @override
  String toString() =>
      'WindPoint('
      'rangeFt: $rangeFt, '
      'headingDeg: $headingDeg, '
      'speedMph: $speedMph, '
      'heightFt: $heightFt'
      ')';
}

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
