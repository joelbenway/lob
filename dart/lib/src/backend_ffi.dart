// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

@DefaultAsset('package:lob/src/backend_ffi.dart')
library;

import 'dart:ffi';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

import 'abi_version.dart';
import 'api.dart';
import 'backend.dart';
import 'validation.dart';

final class _LobWindPoint extends Struct {
  @Double()
  external double rangeFt;

  @Double()
  external double originDeg;

  @Double()
  external double speedMph;

  @Double()
  external double heightFt;
}

final class _LobOutput extends Struct {
  @Uint32()
  external int range;

  @Uint32()
  external int energy;

  @Double()
  external double velocity;

  @Double()
  external double elevation;

  @Double()
  external double deflection;

  @Double()
  external double timeOfFlight;
}

/// Exposed for ABI layout testing without adding a `meta` dependency.
int get lobOutputStructSizeForTest => sizeOf<_LobOutput>();

// ---- Native C ABI declarations (all 97 LOB_EXPORT symbols in lob.h) ----

// 1-7: Version, sizes, and builder lifecycle
@Native<Pointer<Utf8> Function()>(symbol: 'LobVersion')
external Pointer<Utf8> _lobVersion();

@Native<Size Function()>(symbol: 'LobBuilderSize')
external int _lobBuilderSize();

@Native<Size Function()>(symbol: 'LobContextSize')
external int _lobContextSize();

@Native<Void Function(Pointer<Uint8>)>(symbol: 'LobBuilderInit')
external void _lobBuilderInit(Pointer<Uint8> pbuilder);

@Native<Void Function(Pointer<Uint8>)>(symbol: 'LobBuilderDestroy')
external void _lobBuilderDestroy(Pointer<Uint8> pbuilder);

@Native<Void Function(Pointer<Uint8>, Pointer<Uint8>)>(symbol: 'LobBuilderCopy')
external void _lobBuilderCopy(Pointer<Uint8> dst, Pointer<Uint8> src);

@Native<Pointer<Uint8> Function(Pointer<Uint8>)>(symbol: 'LobBuilderReset')
external Pointer<Uint8> _lobBuilderReset(Pointer<Uint8> pbuilder);

// 8-48: Builder setters (41)
@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderBallisticCoefficientPsi',
)
external Pointer<Uint8> _lobBuilderBallisticCoefficientPsi(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint8)>(
  symbol: 'LobBuilderBCAtmosphere',
)
external Pointer<Uint8> _lobBuilderBcAtmosphere(
  Pointer<Uint8> pbuilder,
  int type,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint8)>(
  symbol: 'LobBuilderBCDragFunction',
)
external Pointer<Uint8> _lobBuilderBcDragFunction(
  Pointer<Uint8> pbuilder,
  int type,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderDiameterInch',
)
external Pointer<Uint8> _lobBuilderDiameterInch(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderMeplatDiameterInch',
)
external Pointer<Uint8> _lobBuilderMeplatDiameterInch(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderBaseDiameterInch',
)
external Pointer<Uint8> _lobBuilderBaseDiameterInch(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderLengthInch',
)
external Pointer<Uint8> _lobBuilderLengthInch(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderNoseLengthInch',
)
external Pointer<Uint8> _lobBuilderNoseLengthInch(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderTailLengthInch',
)
external Pointer<Uint8> _lobBuilderTailLengthInch(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderOgiveRtR',
)
external Pointer<Uint8> _lobBuilderOgiveRtR(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<
  Pointer<Uint8> Function(Pointer<Uint8>, Pointer<Float>, Pointer<Float>, Size)
>(symbol: 'LobBuilderSplineFitTable')
external Pointer<Uint8> _lobBuilderSplineFitTable(
  Pointer<Uint8> pbuilder,
  Pointer<Float> pmachs,
  Pointer<Float> pdrags,
  int size,
);

@Native<
  Pointer<Uint8> Function(Pointer<Uint8>, Pointer<Float>, Pointer<Float>, Size)
>(symbol: 'LobBuilderBCVelocityBands')
external Pointer<Uint8> _lobBuilderBcVelocityBands(
  Pointer<Uint8> pbuilder,
  Pointer<Float> pfps,
  Pointer<Float> pbcs,
  int size,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Pointer<Float>)>(
  symbol: 'LobBuilderSplineCoefficients',
)
external Pointer<Uint8> _lobBuilderSplineCoefficients(
  Pointer<Uint8> pbuilder,
  Pointer<Float> pcoefs,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderMassGrains',
)
external Pointer<Uint8> _lobBuilderMassGrains(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderInitialVelocityFps',
)
external Pointer<Uint8> _lobBuilderInitialVelocityFps(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderOpticHeightInches',
)
external Pointer<Uint8> _lobBuilderOpticHeightInches(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderOpticLateralOffsetInches',
)
external Pointer<Uint8> _lobBuilderOpticLateralOffsetInches(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderTwistInchesPerTurn',
)
external Pointer<Uint8> _lobBuilderTwistInchesPerTurn(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderZeroAngleMOA',
)
external Pointer<Uint8> _lobBuilderZeroAngleMoa(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderZeroAzimuthMOA',
)
external Pointer<Uint8> _lobBuilderZeroAzimuthMoa(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderZeroDistanceYds',
)
external Pointer<Uint8> _lobBuilderZeroDistanceYds(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderZeroImpactHeightInches',
)
external Pointer<Uint8> _lobBuilderZeroImpactHeightInches(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderAltitudeOfFiringSiteFt',
)
external Pointer<Uint8> _lobBuilderAltitudeOfFiringSiteFt(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderAirPressureInHg',
)
external Pointer<Uint8> _lobBuilderAirPressureInHg(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderAltitudeOfBarometerFt',
)
external Pointer<Uint8> _lobBuilderAltitudeOfBarometerFt(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderTemperatureDegF',
)
external Pointer<Uint8> _lobBuilderTemperatureDegF(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderAltitudeOfThermometerFt',
)
external Pointer<Uint8> _lobBuilderAltitudeOfThermometerFt(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderRelativeHumidityPercent',
)
external Pointer<Uint8> _lobBuilderRelativeHumidityPercent(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint8)>(
  symbol: 'LobBuilderWindHeading',
)
external Pointer<Uint8> _lobBuilderWindHeading(
  Pointer<Uint8> pbuilder,
  int value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderWindHeadingDeg',
)
external Pointer<Uint8> _lobBuilderWindHeadingDeg(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint8)>(
  symbol: 'LobBuilderWindOrigin',
)
external Pointer<Uint8> _lobBuilderWindOrigin(
  Pointer<Uint8> pbuilder,
  int value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderWindOriginDeg',
)
external Pointer<Uint8> _lobBuilderWindOriginDeg(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderWindSpeedFps',
)
external Pointer<Uint8> _lobBuilderWindSpeedFps(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderWindSpeedMph',
)
external Pointer<Uint8> _lobBuilderWindSpeedMph(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Pointer<_LobWindPoint>, Size)>(
  symbol: 'LobBuilderWindProfile',
)
external Pointer<Uint8> _lobBuilderWindProfile(
  Pointer<Uint8> pbuilder,
  Pointer<_LobWindPoint> ppoints,
  int count,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Pointer<_LobWindPoint>, Size)>(
  symbol: 'LobBuilderWindProfileHeading',
)
external Pointer<Uint8> _lobBuilderWindProfileHeading(
  Pointer<Uint8> pbuilder,
  Pointer<_LobWindPoint> ppoints,
  int count,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderWindShearExponent',
)
external Pointer<Uint8> _lobBuilderWindShearExponent(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderAzimuthDeg',
)
external Pointer<Uint8> _lobBuilderAzimuthDeg(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderLatitudeDeg',
)
external Pointer<Uint8> _lobBuilderLatitudeDeg(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderRangeAngleDeg',
)
external Pointer<Uint8> _lobBuilderRangeAngleDeg(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint16)>(
  symbol: 'LobBuilderMinimumSpeed',
)
external Pointer<Uint8> _lobBuilderMinimumSpeed(
  Pointer<Uint8> pbuilder,
  int value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint16)>(
  symbol: 'LobBuilderMinimumEnergy',
)
external Pointer<Uint8> _lobBuilderMinimumEnergy(
  Pointer<Uint8> pbuilder,
  int value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Double)>(
  symbol: 'LobBuilderMaximumTime',
)
external Pointer<Uint8> _lobBuilderMaximumTime(
  Pointer<Uint8> pbuilder,
  double value,
);

@Native<Pointer<Uint8> Function(Pointer<Uint8>, Uint16)>(
  symbol: 'LobBuilderStepSize',
)
external Pointer<Uint8> _lobBuilderStepSize(Pointer<Uint8> pbuilder, int value);

// 49-50: Build and context error inspection
@Native<Void Function(Pointer<Uint8>, Pointer<Uint8>)>(
  symbol: 'LobBuilderBuild',
)
external void _lobBuilderBuild(Pointer<Uint8> pbuilder, Pointer<Uint8> presult);

@Native<Uint8 Function(Pointer<Uint8>)>(symbol: 'LobContextError')
external int _lobContextError(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(symbol: 'LobContextSpeedOfSoundFps')
external double _lobContextSpeedOfSoundFps(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(
  symbol: 'LobContextAirDensityLbsPerCuFt',
)
external double _lobContextAirDensityLbsPerCuFt(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(symbol: 'LobContextGravityFpsSq')
external double _lobContextGravityFpsSq(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(symbol: 'LobContextZeroAngleMoa')
external double _lobContextZeroAngleMoa(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(symbol: 'LobContextZeroAzimuthMoa')
external double _lobContextZeroAzimuthMoa(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(symbol: 'LobContextStabilityFactor')
external double _lobContextStabilityFactor(Pointer<Uint8> pctx);

@Native<Double Function(Pointer<Uint8>)>(symbol: 'LobContextAerodynamicJumpMoa')
external double _lobContextAerodynamicJumpMoa(Pointer<Uint8> pctx);

@Native<Size Function(Pointer<Uint8>, Pointer<Float>, Size)>(
  symbol: 'LobContextSplineCoefficients',
)
external int _lobContextSplineCoefficients(
  Pointer<Uint8> pctx,
  Pointer<Float> pcoefs,
  int count,
);

// 51-54: Solvers (4)
@Native<
  Size Function(Pointer<Uint8>, Pointer<Uint32>, Pointer<_LobOutput>, Size)
>(symbol: 'LobSolve')
external int _lobSolve(
  Pointer<Uint8> pctx,
  Pointer<Uint32> pranges,
  Pointer<_LobOutput> pouts,
  int size,
);

@Native<
  Size Function(Pointer<Uint8>, Pointer<Uint32>, Pointer<_LobOutput>, Size)
>(symbol: 'LobSolveELR')
external int _lobSolveElr(
  Pointer<Uint8> pctx,
  Pointer<Uint32> pranges,
  Pointer<_LobOutput> pouts,
  int size,
);

@Native<
  Size Function(Pointer<Uint8>, Pointer<Uint32>, Pointer<_LobOutput>, Size)
>(symbol: 'LobSolveInverse')
external int _lobSolveInverse(
  Pointer<Uint8> pctx,
  Pointer<Uint32> pranges,
  Pointer<_LobOutput> pouts,
  int size,
);

@Native<
  Size Function(Pointer<Uint8>, Pointer<Uint32>, Pointer<_LobOutput>, Size)
>(symbol: 'LobSolveInverseELR')
external int _lobSolveInverseElr(
  Pointer<Uint8> pctx,
  Pointer<Uint32> pranges,
  Pointer<_LobOutput> pouts,
  int size,
);

// 55-97: Unit conversions (43)
@Native<Double Function(Double)>(symbol: 'LobMoaToMil')
external double _lobMoaToMil(double value);

@Native<Double Function(Double)>(symbol: 'LobMoaToDeg')
external double _lobMoaToDeg(double value);

@Native<Double Function(Double)>(symbol: 'LobMoaToIphy')
external double _lobMoaToIphy(double value);

@Native<Double Function(Double, Double)>(symbol: 'LobMoaToInch')
external double _lobMoaToInch(double value, double rangeFt);

@Native<Double Function(Double)>(symbol: 'LobMilToMoa')
external double _lobMilToMoa(double value);

@Native<Double Function(Double)>(symbol: 'LobMilToDeg')
external double _lobMilToDeg(double value);

@Native<Double Function(Double)>(symbol: 'LobMilToIphy')
external double _lobMilToIphy(double value);

@Native<Double Function(Double, Double)>(symbol: 'LobMilToInch')
external double _lobMilToInch(double value, double rangeFt);

@Native<Double Function(Double)>(symbol: 'LobDegToMoa')
external double _lobDegToMoa(double value);

@Native<Double Function(Double)>(symbol: 'LobDegToMil')
external double _lobDegToMil(double value);

@Native<Double Function(Double, Double)>(symbol: 'LobInchToMoa')
external double _lobInchToMoa(double value, double rangeFt);

@Native<Double Function(Double, Double)>(symbol: 'LobInchToMil')
external double _lobInchToMil(double value, double rangeFt);

@Native<Double Function(Double, Double)>(symbol: 'LobInchToDeg')
external double _lobInchToDeg(double value, double rangeFt);

@Native<Double Function(Double)>(symbol: 'LobJToFtLbs')
external double _lobJToFtLbs(double value);

@Native<Double Function(Double)>(symbol: 'LobFtLbsToJ')
external double _lobFtLbsToJ(double value);

@Native<Double Function(Double)>(symbol: 'LobMToYd')
external double _lobMToYd(double value);

@Native<Double Function(Double)>(symbol: 'LobYdToFt')
external double _lobYdToFt(double value);

@Native<Double Function(Double)>(symbol: 'LobMToFt')
external double _lobMToFt(double value);

@Native<Double Function(Double)>(symbol: 'LobFtToIn')
external double _lobFtToIn(double value);

@Native<Double Function(Double)>(symbol: 'LobMmToIn')
external double _lobMmToIn(double value);

@Native<Double Function(Double)>(symbol: 'LobCmToIn')
external double _lobCmToIn(double value);

@Native<Double Function(Double)>(symbol: 'LobYdToM')
external double _lobYdToM(double value);

@Native<Double Function(Double)>(symbol: 'LobFtToM')
external double _lobFtToM(double value);

@Native<Double Function(Double)>(symbol: 'LobFtToYd')
external double _lobFtToYd(double value);

@Native<Double Function(Double)>(symbol: 'LobInToMm')
external double _lobInToMm(double value);

@Native<Double Function(Double)>(symbol: 'LobInToCm')
external double _lobInToCm(double value);

@Native<Double Function(Double)>(symbol: 'LobInToFt')
external double _lobInToFt(double value);

@Native<Double Function(Double)>(symbol: 'LobPaToInHg')
external double _lobPaToInHg(double value);

@Native<Double Function(Double)>(symbol: 'LobMbarToInHg')
external double _lobMbarToInHg(double value);

@Native<Double Function(Double)>(symbol: 'LobPsiToInHg')
external double _lobPsiToInHg(double value);

@Native<Double Function(Double)>(symbol: 'LobLbsToGrain')
external double _lobLbsToGrain(double value);

@Native<Double Function(Double)>(symbol: 'LobGToGrain')
external double _lobGToGrain(double value);

@Native<Double Function(Double)>(symbol: 'LobKgToGrain')
external double _lobKgToGrain(double value);

@Native<Double Function(Double)>(symbol: 'LobKgSqMToPmsi')
external double _lobKgSqMToPmsi(double value);

@Native<Double Function(Double)>(symbol: 'LobFpsToMps')
external double _lobFpsToMps(double value);

@Native<Double Function(Double)>(symbol: 'LobMpsToFps')
external double _lobMpsToFps(double value);

@Native<Double Function(Double)>(symbol: 'LobKphToMph')
external double _lobKphToMph(double value);

@Native<Double Function(Double)>(symbol: 'LobKnToMph')
external double _lobKnToMph(double value);

@Native<Double Function(Double)>(symbol: 'LobMsToS')
external double _lobMsToS(double value);

@Native<Double Function(Double)>(symbol: 'LobUsToS')
external double _lobUsToS(double value);

@Native<Double Function(Double)>(symbol: 'LobSToMs')
external double _lobSToMs(double value);

@Native<Double Function(Double)>(symbol: 'LobSToUs')
external double _lobSToUs(double value);

@Native<Double Function(Double)>(symbol: 'LobDegCToDegF')
external double _lobDegCToDegF(double value);

// ---- Native backend implementation ----

final _FfiLobBackend _backendInstance = _FfiLobBackend();

/// Native `dart:ffi` [LobBackend] singleton.
LobBackend get backend => _backendInstance;

final class _FfiLobBackend implements LobBackend {
  bool _initialized = false;
  late int _builderSize;
  late int _contextSize;

  void _ensureInitialized() {
    if (_initialized) {
      return;
    }
    final ver = _lobVersion().toDartString();
    verifyAbiVersion(ver);
    _builderSize = _lobBuilderSize();
    _contextSize = _lobContextSize();
    _initialized = true;
  }

  @override
  Future<void> initialize() async {
    _ensureInitialized();
  }

  @override
  String version() {
    _ensureInitialized();
    return _lobVersion().toDartString();
  }

  @override
  BuilderHandle createBuilder() {
    _ensureInitialized();
    final ptr = calloc.allocate<Uint8>(_builderSize);
    assert(
      ptr.address % 8 == 0,
      'LobBuilder allocation must be 8-byte aligned',
    );
    try {
      _lobBuilderInit(ptr);
      return _FfiBuilderHandle(this, ptr);
    } catch (_) {
      calloc.free(ptr);
      rethrow;
    }
  }

  @override
  double moaToMil(double value) {
    _ensureInitialized();
    return _lobMoaToMil(value);
  }

  @override
  double moaToDeg(double value) {
    _ensureInitialized();
    return _lobMoaToDeg(value);
  }

  @override
  double moaToIphy(double value) {
    _ensureInitialized();
    return _lobMoaToIphy(value);
  }

  @override
  double moaToInch(double value, double rangeFt) {
    _ensureInitialized();
    return _lobMoaToInch(value, rangeFt);
  }

  @override
  double milToMoa(double value) {
    _ensureInitialized();
    return _lobMilToMoa(value);
  }

  @override
  double milToDeg(double value) {
    _ensureInitialized();
    return _lobMilToDeg(value);
  }

  @override
  double milToIphy(double value) {
    _ensureInitialized();
    return _lobMilToIphy(value);
  }

  @override
  double milToInch(double value, double rangeFt) {
    _ensureInitialized();
    return _lobMilToInch(value, rangeFt);
  }

  @override
  double degToMoa(double value) {
    _ensureInitialized();
    return _lobDegToMoa(value);
  }

  @override
  double degToMil(double value) {
    _ensureInitialized();
    return _lobDegToMil(value);
  }

  @override
  double inchToMoa(double value, double rangeFt) {
    _ensureInitialized();
    return _lobInchToMoa(value, rangeFt);
  }

  @override
  double inchToMil(double value, double rangeFt) {
    _ensureInitialized();
    return _lobInchToMil(value, rangeFt);
  }

  @override
  double inchToDeg(double value, double rangeFt) {
    _ensureInitialized();
    return _lobInchToDeg(value, rangeFt);
  }

  @override
  double jToFtLbs(double value) {
    _ensureInitialized();
    return _lobJToFtLbs(value);
  }

  @override
  double ftLbsToJ(double value) {
    _ensureInitialized();
    return _lobFtLbsToJ(value);
  }

  @override
  double mToYd(double value) {
    _ensureInitialized();
    return _lobMToYd(value);
  }

  @override
  double ydToFt(double value) {
    _ensureInitialized();
    return _lobYdToFt(value);
  }

  @override
  double mToFt(double value) {
    _ensureInitialized();
    return _lobMToFt(value);
  }

  @override
  double ftToIn(double value) {
    _ensureInitialized();
    return _lobFtToIn(value);
  }

  @override
  double mmToIn(double value) {
    _ensureInitialized();
    return _lobMmToIn(value);
  }

  @override
  double cmToIn(double value) {
    _ensureInitialized();
    return _lobCmToIn(value);
  }

  @override
  double ydToM(double value) {
    _ensureInitialized();
    return _lobYdToM(value);
  }

  @override
  double ftToM(double value) {
    _ensureInitialized();
    return _lobFtToM(value);
  }

  @override
  double ftToYd(double value) {
    _ensureInitialized();
    return _lobFtToYd(value);
  }

  @override
  double inToMm(double value) {
    _ensureInitialized();
    return _lobInToMm(value);
  }

  @override
  double inToCm(double value) {
    _ensureInitialized();
    return _lobInToCm(value);
  }

  @override
  double inToFt(double value) {
    _ensureInitialized();
    return _lobInToFt(value);
  }

  @override
  double paToInHg(double value) {
    _ensureInitialized();
    return _lobPaToInHg(value);
  }

  @override
  double mbarToInHg(double value) {
    _ensureInitialized();
    return _lobMbarToInHg(value);
  }

  @override
  double psiToInHg(double value) {
    _ensureInitialized();
    return _lobPsiToInHg(value);
  }

  @override
  double lbsToGrain(double value) {
    _ensureInitialized();
    return _lobLbsToGrain(value);
  }

  @override
  double gToGrain(double value) {
    _ensureInitialized();
    return _lobGToGrain(value);
  }

  @override
  double kgToGrain(double value) {
    _ensureInitialized();
    return _lobKgToGrain(value);
  }

  @override
  double kgSqMToPmsi(double value) {
    _ensureInitialized();
    return _lobKgSqMToPmsi(value);
  }

  @override
  double fpsToMps(double value) {
    _ensureInitialized();
    return _lobFpsToMps(value);
  }

  @override
  double mpsToFps(double value) {
    _ensureInitialized();
    return _lobMpsToFps(value);
  }

  @override
  double kphToMph(double value) {
    _ensureInitialized();
    return _lobKphToMph(value);
  }

  @override
  double knToMph(double value) {
    _ensureInitialized();
    return _lobKnToMph(value);
  }

  @override
  double msToS(double value) {
    _ensureInitialized();
    return _lobMsToS(value);
  }

  @override
  double usToS(double value) {
    _ensureInitialized();
    return _lobUsToS(value);
  }

  @override
  double sToMs(double value) {
    _ensureInitialized();
    return _lobSToMs(value);
  }

  @override
  double sToUs(double value) {
    _ensureInitialized();
    return _lobSToUs(value);
  }

  @override
  double degCToDegF(double value) {
    _ensureInitialized();
    return _lobDegCToDegF(value);
  }
}

/// Separate finalizer token holding native pointers owned by a builder.
///
/// Must NEVER reference [_FfiBuilderHandle] so GC can collect the handle.
final class _BuilderNativeState {
  _BuilderNativeState(this.builderPtr);

  Pointer<Uint8>? builderPtr;
  Pointer<Float>? dragBuf1;
  Pointer<Float>? dragBuf2;
  Pointer<_LobWindPoint>? windBuf;

  void releaseInputBuffers() {
    final d1 = dragBuf1;
    if (d1 != null) {
      dragBuf1 = null;
      calloc.free(d1);
    }
    final d2 = dragBuf2;
    if (d2 != null) {
      dragBuf2 = null;
      calloc.free(d2);
    }
    final w = windBuf;
    if (w != null) {
      windBuf = null;
      calloc.free(w);
    }
  }

  void releaseAll() {
    final ptr = builderPtr;
    if (ptr != null) {
      builderPtr = null;
      _lobBuilderDestroy(ptr);
      calloc.free(ptr);
    }
    releaseInputBuffers();
  }
}

final class _FfiBuilderHandle implements BuilderHandle, Finalizable {
  _FfiBuilderHandle(this._backend, Pointer<Uint8> builderPtr)
    : _state = _BuilderNativeState(builderPtr) {
    _finalizer.attach(this, _state, detach: _state);
  }

  static final Finalizer<_BuilderNativeState> _finalizer = Finalizer(
    (state) => state.releaseAll(),
  );

  final _FfiLobBackend _backend;
  final _BuilderNativeState _state;
  bool _disposed = false;

  void _ensureNotDisposed() {
    if (_disposed) {
      throw StateError('Builder has been disposed');
    }
  }

  void _setFloatPairBuffers(
    List<double> xs,
    List<double> ys,
    String xName,
    String yName,
    Pointer<Uint8> Function(Pointer<Uint8>, Pointer<Float>, Pointer<Float>, int)
    setter,
  ) {
    _ensureNotDisposed();
    requireEqualLength(xs, ys, xName, yName);
    final count = xs.length;
    final allocCount = count == 0 ? 1 : count;
    final newBuf1 = calloc<Float>(allocCount);
    Pointer<Float>? newBuf2;
    var committed = false;
    try {
      newBuf2 = calloc<Float>(allocCount);
      for (var i = 0; i < count; i++) {
        newBuf1[i] = xs[i];
        newBuf2[i] = ys[i];
      }
      setter(_state.builderPtr!, newBuf1, newBuf2, count);
      final old1 = _state.dragBuf1;
      final old2 = _state.dragBuf2;
      _state.dragBuf1 = newBuf1;
      _state.dragBuf2 = newBuf2;
      committed = true;
      if (old1 != null) {
        calloc.free(old1);
      }
      if (old2 != null) {
        calloc.free(old2);
      }
    } finally {
      if (!committed) {
        calloc.free(newBuf1);
        if (newBuf2 != null) {
          calloc.free(newBuf2);
        }
      }
    }
  }

  @override
  void ballisticCoefficientPsi(double value) {
    _ensureNotDisposed();
    _lobBuilderBallisticCoefficientPsi(_state.builderPtr!, value);
  }

  @override
  void bcAtmosphere(int value) {
    _ensureNotDisposed();
    _lobBuilderBcAtmosphere(_state.builderPtr!, value);
  }

  @override
  void bcDragFunction(int value) {
    _ensureNotDisposed();
    _lobBuilderBcDragFunction(_state.builderPtr!, value);
  }

  @override
  void diameterInch(double value) {
    _ensureNotDisposed();
    _lobBuilderDiameterInch(_state.builderPtr!, value);
  }

  @override
  void meplatDiameterInch(double value) {
    _ensureNotDisposed();
    _lobBuilderMeplatDiameterInch(_state.builderPtr!, value);
  }

  @override
  void baseDiameterInch(double value) {
    _ensureNotDisposed();
    _lobBuilderBaseDiameterInch(_state.builderPtr!, value);
  }

  @override
  void lengthInch(double value) {
    _ensureNotDisposed();
    _lobBuilderLengthInch(_state.builderPtr!, value);
  }

  @override
  void noseLengthInch(double value) {
    _ensureNotDisposed();
    _lobBuilderNoseLengthInch(_state.builderPtr!, value);
  }

  @override
  void tailLengthInch(double value) {
    _ensureNotDisposed();
    _lobBuilderTailLengthInch(_state.builderPtr!, value);
  }

  @override
  void ogiveRtR(double value) {
    _ensureNotDisposed();
    _lobBuilderOgiveRtR(_state.builderPtr!, value);
  }

  @override
  void machVsDragTable(List<double> machs, List<double> drags) {
    _setFloatPairBuffers(
      machs,
      drags,
      'machs',
      'drags',
      _lobBuilderSplineFitTable,
    );
  }

  @override
  void bcVelocityBands(List<double> fps, List<double> bcs) {
    _setFloatPairBuffers(fps, bcs, 'fps', 'bcs', _lobBuilderBcVelocityBands);
  }

  @override
  void splineCoefficients(List<double> coefs) {
    _ensureNotDisposed();
    if (coefs.length != splineCoefCount) {
      throw ArgumentError.value(
        coefs.length,
        'coefs',
        'must have length $splineCoefCount',
      );
    }
    final newBuf = calloc<Float>(splineCoefCount);
    var committed = false;
    try {
      for (var i = 0; i < splineCoefCount; i++) {
        newBuf[i] = coefs[i];
      }
      _lobBuilderSplineCoefficients(_state.builderPtr!, newBuf);
      final old1 = _state.dragBuf1;
      final old2 = _state.dragBuf2;
      _state.dragBuf1 = newBuf;
      _state.dragBuf2 = null;
      committed = true;
      if (old1 != null) {
        calloc.free(old1);
      }
      if (old2 != null) {
        calloc.free(old2);
      }
    } finally {
      if (!committed) {
        calloc.free(newBuf);
      }
    }
  }

  @override
  void massGrains(double value) {
    _ensureNotDisposed();
    _lobBuilderMassGrains(_state.builderPtr!, value);
  }

  @override
  void initialVelocityFps(double value) {
    _ensureNotDisposed();
    _lobBuilderInitialVelocityFps(_state.builderPtr!, value);
  }

  @override
  void opticHeightInches(double value) {
    _ensureNotDisposed();
    _lobBuilderOpticHeightInches(_state.builderPtr!, value);
  }

  @override
  void opticLateralOffsetInches(double value) {
    _ensureNotDisposed();
    _lobBuilderOpticLateralOffsetInches(_state.builderPtr!, value);
  }

  @override
  void twistInchesPerTurn(double value) {
    _ensureNotDisposed();
    _lobBuilderTwistInchesPerTurn(_state.builderPtr!, value);
  }

  @override
  void zeroAngleMoa(double value) {
    _ensureNotDisposed();
    _lobBuilderZeroAngleMoa(_state.builderPtr!, value);
  }

  @override
  void zeroAzimuthMoa(double value) {
    _ensureNotDisposed();
    _lobBuilderZeroAzimuthMoa(_state.builderPtr!, value);
  }

  @override
  void zeroDistanceYds(double value) {
    _ensureNotDisposed();
    _lobBuilderZeroDistanceYds(_state.builderPtr!, value);
  }

  @override
  void zeroImpactHeightInches(double value) {
    _ensureNotDisposed();
    _lobBuilderZeroImpactHeightInches(_state.builderPtr!, value);
  }

  @override
  void altitudeOfFiringSiteFt(double value) {
    _ensureNotDisposed();
    _lobBuilderAltitudeOfFiringSiteFt(_state.builderPtr!, value);
  }

  @override
  void airPressureInHg(double value) {
    _ensureNotDisposed();
    _lobBuilderAirPressureInHg(_state.builderPtr!, value);
  }

  @override
  void altitudeOfBarometerFt(double value) {
    _ensureNotDisposed();
    _lobBuilderAltitudeOfBarometerFt(_state.builderPtr!, value);
  }

  @override
  void temperatureDegF(double value) {
    _ensureNotDisposed();
    _lobBuilderTemperatureDegF(_state.builderPtr!, value);
  }

  @override
  void altitudeOfThermometerFt(double value) {
    _ensureNotDisposed();
    _lobBuilderAltitudeOfThermometerFt(_state.builderPtr!, value);
  }

  @override
  void relativeHumidityPercent(double value) {
    _ensureNotDisposed();
    _lobBuilderRelativeHumidityPercent(_state.builderPtr!, value);
  }

  @override
  void windHeadingClock(int value) {
    _ensureNotDisposed();
    _lobBuilderWindHeading(_state.builderPtr!, value);
  }

  @override
  void windHeadingDeg(double value) {
    _ensureNotDisposed();
    _lobBuilderWindHeadingDeg(_state.builderPtr!, value);
  }

  @override
  void windOriginClock(int value) {
    _ensureNotDisposed();
    _lobBuilderWindOrigin(_state.builderPtr!, value);
  }

  @override
  void windOriginDeg(double value) {
    _ensureNotDisposed();
    _lobBuilderWindOriginDeg(_state.builderPtr!, value);
  }

  @override
  void windSpeedFps(double value) {
    _ensureNotDisposed();
    _lobBuilderWindSpeedFps(_state.builderPtr!, value);
  }

  @override
  void windSpeedMph(double value) {
    _ensureNotDisposed();
    _lobBuilderWindSpeedMph(_state.builderPtr!, value);
  }

  void _windProfileImpl(List<WindPoint> points, {required bool origin}) {
    _ensureNotDisposed();
    void install(Pointer<_LobWindPoint> ptr, int count) {
      if (origin) {
        _lobBuilderWindProfileHeading(_state.builderPtr!, ptr, count);
      } else {
        _lobBuilderWindProfile(_state.builderPtr!, ptr, count);
      }
    }

    if (points.isEmpty) {
      install(nullptr, 0);
      final old = _state.windBuf;
      _state.windBuf = null;
      if (old != null) {
        calloc.free(old);
      }
      return;
    }
    final count = points.length;
    final newBuf = calloc<_LobWindPoint>(count);
    var committed = false;
    try {
      for (var i = 0; i < count; i++) {
        final point = points[i];
        final slot = newBuf[i];
        slot.rangeFt = point.rangeFt;
        slot.originDeg = point.originDeg;
        slot.speedMph = point.speedMph;
        slot.heightFt = point.heightFt ?? double.nan;
      }
      install(newBuf, count);
      final old = _state.windBuf;
      _state.windBuf = newBuf;
      committed = true;
      if (old != null) {
        calloc.free(old);
      }
    } finally {
      if (!committed) {
        calloc.free(newBuf);
      }
    }
  }

  @override
  void windProfile(List<WindPoint> points) =>
      _windProfileImpl(points, origin: false);

  @override
  void windProfileHeading(List<WindPoint> points) =>
      _windProfileImpl(points, origin: true);

  @override
  void windShearExponent(double value) {
    _ensureNotDisposed();
    _lobBuilderWindShearExponent(_state.builderPtr!, value);
  }

  @override
  void azimuthDeg(double value) {
    _ensureNotDisposed();
    _lobBuilderAzimuthDeg(_state.builderPtr!, value);
  }

  @override
  void latitudeDeg(double value) {
    _ensureNotDisposed();
    _lobBuilderLatitudeDeg(_state.builderPtr!, value);
  }

  @override
  void rangeAngleDeg(double value) {
    _ensureNotDisposed();
    _lobBuilderRangeAngleDeg(_state.builderPtr!, value);
  }

  @override
  void minimumSpeed(int value) {
    _ensureNotDisposed();
    _lobBuilderMinimumSpeed(_state.builderPtr!, value);
  }

  @override
  void minimumEnergy(int value) {
    _ensureNotDisposed();
    _lobBuilderMinimumEnergy(_state.builderPtr!, value);
  }

  @override
  void maximumTime(double value) {
    _ensureNotDisposed();
    _lobBuilderMaximumTime(_state.builderPtr!, value);
  }

  @override
  void stepSize(int value) {
    _ensureNotDisposed();
    _lobBuilderStepSize(_state.builderPtr!, value);
  }

  @override
  void reset() {
    _ensureNotDisposed();
    _lobBuilderReset(_state.builderPtr!);
    _state.releaseInputBuffers();
  }

  @override
  ContextHandle build() {
    _ensureNotDisposed();
    final ctxSize = _backend._contextSize;
    final ctxPtr = calloc.allocate<Uint8>(ctxSize);
    assert(
      ctxPtr.address % 8 == 0,
      'LobContext allocation must be 8-byte aligned',
    );
    var transferred = false;
    try {
      _lobBuilderBuild(_state.builderPtr!, ctxPtr);
      final errorCode = _lobContextError(ctxPtr);
      if (errorCode != 0) {
        throw LobError(errorCode);
      }
      final handle = _FfiContextHandle(ctxPtr, ctxSize);
      transferred = true;
      return handle;
    } finally {
      if (!transferred) {
        calloc.free(ctxPtr);
      }
    }
  }

  @override
  void dispose() {
    if (_disposed) {
      return;
    }
    _disposed = true;
    _finalizer.detach(_state);
    _state.releaseAll();
  }
}

final class _FfiContextHandle implements ContextHandle, Finalizable {
  _FfiContextHandle(this._ptr, int size) {
    _finalizer.attach(
      this,
      _ptr.cast<Void>(),
      detach: _detachToken,
      externalSize: size,
    );
  }

  static final NativeFinalizer _finalizer = NativeFinalizer(calloc.nativeFree);

  final Pointer<Uint8> _ptr;
  final Object _detachToken = Object();
  bool _disposed = false;

  void _ensureNotDisposed() {
    if (_disposed) {
      throw StateError('Context has been disposed');
    }
  }

  @override
  List<ForwardRow> solve(List<int> rangesFt, {required bool elr}) {
    _ensureNotDisposed();
    if (rangesFt.isEmpty) {
      return const [];
    }
    final count = rangesFt.length;
    final rangesPtr = calloc<Uint32>(count);
    Pointer<_LobOutput>? outsPtr;
    try {
      outsPtr = calloc<_LobOutput>(count);
      for (var i = 0; i < count; i++) {
        rangesPtr[i] = rangesFt[i];
      }
      final solved = elr
          ? _lobSolveElr(_ptr, rangesPtr, outsPtr, count)
          : _lobSolve(_ptr, rangesPtr, outsPtr, count);
      final sosFps = _lobContextSpeedOfSoundFps(_ptr);
      return List<ForwardRow>.generate(solved, (i) {
        final out = outsPtr![i];
        return ForwardRow(
          rangeFt: out.range,
          rangeYds: _lobFtToYd(out.range.toDouble()),
          velocityFps: out.velocity,
          energyFtLbs: out.energy,
          elevationInch: out.elevation,
          deflectionInch: out.deflection,
          timeOfFlightSec: out.timeOfFlight,
          mach: out.velocity / sosFps,
        );
      }, growable: false);
    } finally {
      calloc.free(rangesPtr);
      if (outsPtr != null) {
        calloc.free(outsPtr);
      }
    }
  }

  @override
  List<InverseRow> solveInverse(List<int> rangesFt, {required bool elr}) {
    _ensureNotDisposed();
    if (rangesFt.isEmpty) {
      return const [];
    }
    final count = rangesFt.length;
    final rangesPtr = calloc<Uint32>(count);
    Pointer<_LobOutput>? outsPtr;
    try {
      outsPtr = calloc<_LobOutput>(count);
      for (var i = 0; i < count; i++) {
        rangesPtr[i] = rangesFt[i];
      }
      final solved = elr
          ? _lobSolveInverseElr(_ptr, rangesPtr, outsPtr, count)
          : _lobSolveInverse(_ptr, rangesPtr, outsPtr, count);
      final sosFps = _lobContextSpeedOfSoundFps(_ptr);
      return List<InverseRow>.generate(solved, (i) {
        final out = outsPtr![i];
        return InverseRow(
          rangeFt: out.range,
          rangeYds: _lobFtToYd(out.range.toDouble()),
          velocityFps: out.velocity,
          energyFtLbs: out.energy,
          elevationMoa: out.elevation,
          deflectionMoa: out.deflection,
          timeOfFlightSec: out.timeOfFlight,
          mach: out.velocity / sosFps,
        );
      }, growable: false);
    } finally {
      calloc.free(rangesPtr);
      if (outsPtr != null) {
        calloc.free(outsPtr);
      }
    }
  }

  @override
  double get speedOfSoundFps {
    _ensureNotDisposed();
    return _lobContextSpeedOfSoundFps(_ptr);
  }

  @override
  double get airDensityLbsPerCuFt {
    _ensureNotDisposed();
    return _lobContextAirDensityLbsPerCuFt(_ptr);
  }

  @override
  double get gravityFpsSq {
    _ensureNotDisposed();
    return _lobContextGravityFpsSq(_ptr);
  }

  @override
  double get zeroAngleMoa {
    _ensureNotDisposed();
    return _lobContextZeroAngleMoa(_ptr);
  }

  @override
  double get zeroAzimuthMoa {
    _ensureNotDisposed();
    return _lobContextZeroAzimuthMoa(_ptr);
  }

  @override
  double get stabilityFactor {
    _ensureNotDisposed();
    return _lobContextStabilityFactor(_ptr);
  }

  @override
  double get aerodynamicJumpMoa {
    _ensureNotDisposed();
    return _lobContextAerodynamicJumpMoa(_ptr);
  }

  @override
  Float32List splineCoefficients() {
    _ensureNotDisposed();
    final ptr = calloc<Float>(splineCoefCount);
    try {
      final copied = _lobContextSplineCoefficients(_ptr, ptr, splineCoefCount);
      if (copied != splineCoefCount) {
        throw StateError('Failed to read spline coefficients from context');
      }
      return Float32List.fromList(ptr.asTypedList(splineCoefCount));
    } finally {
      calloc.free(ptr);
    }
  }

  @override
  void dispose() {
    if (_disposed) {
      return;
    }
    _disposed = true;
    _finalizer.detach(_detachToken);
    calloc.free(_ptr);
  }
}

// ---- Internal ABI / lifetime inspection helpers (for unit tests) ----

/// Byte size of the native `LobWindPoint` FFI struct mirror.
int get ffiLobWindPointSize => sizeOf<_LobWindPoint>();

/// Byte size of the native `LobOutput` FFI struct mirror.
int get ffiLobOutputSize => sizeOf<_LobOutput>();

/// Byte size reported by native `LobBuilderSize()`.
int get ffiLobBuilderSize => _lobBuilderSize();

/// Byte size reported by native `LobContextSize()`.
int get ffiLobContextSize => _lobContextSize();

/// Native address of the underlying `LobBuilder` allocation for [handle].
int ffiBuilderAddress(BuilderHandle handle) {
  final ffiHandle = handle as _FfiBuilderHandle;
  ffiHandle._ensureNotDisposed();
  return ffiHandle._state.builderPtr!.address;
}

/// Whether [handle] currently retains native drag-table/bands/spline buffers.
bool ffiBuilderHasRetainedDragBuffers(BuilderHandle handle) {
  final ffiHandle = handle as _FfiBuilderHandle;
  return ffiHandle._state.dragBuf1 != null || ffiHandle._state.dragBuf2 != null;
}

/// Whether [handle] currently retains a native wind-profile buffer.
bool ffiBuilderHasRetainedWindBuffer(BuilderHandle handle) {
  final ffiHandle = handle as _FfiBuilderHandle;
  return ffiHandle._state.windBuf != null;
}

/// Invokes `LobBuilderCopy` between two scalar-only FFI builder handles for
/// ABI testing.
void ffiCopyBuilderForTest(BuilderHandle dst, BuilderHandle src) {
  final ffiDst = dst as _FfiBuilderHandle;
  final ffiSrc = src as _FfiBuilderHandle;
  ffiDst._ensureNotDisposed();
  ffiSrc._ensureNotDisposed();
  if (ffiSrc._state.dragBuf1 != null ||
      ffiSrc._state.dragBuf2 != null ||
      ffiSrc._state.windBuf != null) {
    throw StateError(
      'ffiCopyBuilderForTest does not support sources with retained input '
      'buffers',
    );
  }
  _lobBuilderCopy(ffiDst._state.builderPtr!, ffiSrc._state.builderPtr!);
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
