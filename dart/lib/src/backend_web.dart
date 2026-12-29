// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'dart:async';
import 'dart:convert';
import 'dart:js_interop';
import 'dart:typed_data';

import 'abi_version.dart';
import 'api.dart';
import 'backend.dart';
import 'validation.dart';
import 'wasm_bytes.dart';

const int _windPointDoubleCount = 4;
const int _windPointByteSize =
    _windPointDoubleCount * Float64List.bytesPerElement;
const int _outputDoubleCount = 6;

// ---- Strict dart:js_interop WebAssembly declarations ----

@JS('WebAssembly')
external _WebAssemblyNamespace get _webAssembly;

extension type _WebAssemblyNamespace._(JSObject _) implements JSObject {
  external JSPromise<_WasmInstantiateResult> instantiate(
    JSUint8Array bufferSource,
    _WasmImportObject importObject,
  );
}

extension type _WasmInstantiateResult._(JSObject _) implements JSObject {
  external _WasmInstance get instance;
}

extension type _WasmInstance._(JSObject _) implements JSObject {
  external _WasmExports get exports;
}

extension type _WasmMemory._(JSObject _) implements JSObject {
  external JSArrayBuffer get buffer;
}

extension type _WasmEnvImports._(JSObject _) implements JSObject {
  external factory _WasmEnvImports({
    @JS('emscripten_notify_memory_growth')
    JSFunction emscriptenNotifyMemoryGrowth,
    @JS('__assert_fail') JSFunction assertFail,
    JSFunction abort,
  });
}

extension type _WasiImports._(JSObject _) implements JSObject {
  external factory _WasiImports({
    @JS('proc_exit') JSFunction procExit,
    @JS('fd_close') JSFunction fdClose,
    @JS('fd_seek') JSFunction fdSeek,
    @JS('fd_write') JSFunction fdWrite,
  });
}

extension type _WasmImportObject._(JSObject _) implements JSObject {
  external factory _WasmImportObject({
    _WasmEnvImports env,
    @JS('wasi_snapshot_preview1') _WasiImports wasiSnapshotPreview1,
  });
}

extension type _WasmExports._(JSObject _) implements JSObject {
  external _WasmMemory get memory;

  @JS('_initialize')
  external JSFunction? get initializeHook;

  @JS('_initialize')
  external void callInitialize();

  external int malloc(int byteSize);

  external void free(int ptr);

  // WASM layout / flattening helpers
  @JS('LobWasmWindPointSize')
  external int lobWasmWindPointSize();

  @JS('LobWasmOutputSize')
  external int lobWasmOutputSize();

  @JS('LobWasmOutputsToDoubles')
  external void lobWasmOutputsToDoubles(int pouts, int size, int pdst);

  // Version, sizes, and builder lifecycle
  @JS('LobVersion')
  external int lobVersion();

  @JS('LobBuilderSize')
  external int lobBuilderSize();

  @JS('LobContextSize')
  external int lobContextSize();

  @JS('LobBuilderInit')
  external void lobBuilderInit(int pbuilder);

  @JS('LobBuilderDestroy')
  external void lobBuilderDestroy(int pbuilder);

  @JS('LobBuilderReset')
  external int lobBuilderReset(int pbuilder);

  // Builder setters (41)
  @JS('LobBuilderBallisticCoefficientPsi')
  external int lobBuilderBallisticCoefficientPsi(int pbuilder, double value);

  @JS('LobBuilderBCAtmosphere')
  external int lobBuilderBcAtmosphere(int pbuilder, int type);

  @JS('LobBuilderBCDragFunction')
  external int lobBuilderBcDragFunction(int pbuilder, int type);

  @JS('LobBuilderDiameterInch')
  external int lobBuilderDiameterInch(int pbuilder, double value);

  @JS('LobBuilderMeplatDiameterInch')
  external int lobBuilderMeplatDiameterInch(int pbuilder, double value);

  @JS('LobBuilderBaseDiameterInch')
  external int lobBuilderBaseDiameterInch(int pbuilder, double value);

  @JS('LobBuilderLengthInch')
  external int lobBuilderLengthInch(int pbuilder, double value);

  @JS('LobBuilderNoseLengthInch')
  external int lobBuilderNoseLengthInch(int pbuilder, double value);

  @JS('LobBuilderTailLengthInch')
  external int lobBuilderTailLengthInch(int pbuilder, double value);

  @JS('LobBuilderOgiveRtR')
  external int lobBuilderOgiveRtR(int pbuilder, double value);

  @JS('LobBuilderSplineFitTable')
  external int lobBuilderSplineFitTable(
    int pbuilder,
    int pmachs,
    int pdrags,
    int size,
  );

  @JS('LobBuilderBCVelocityBands')
  external int lobBuilderBcVelocityBands(
    int pbuilder,
    int pfps,
    int pbcs,
    int size,
  );

  @JS('LobBuilderSplineCoefficients')
  external int lobBuilderSplineCoefficients(int pbuilder, int pcoefs);

  @JS('LobBuilderMassGrains')
  external int lobBuilderMassGrains(int pbuilder, double value);

  @JS('LobBuilderInitialVelocityFps')
  external int lobBuilderInitialVelocityFps(int pbuilder, double value);

  @JS('LobBuilderOpticHeightInches')
  external int lobBuilderOpticHeightInches(int pbuilder, double value);

  @JS('LobBuilderOpticLateralOffsetInches')
  external int lobBuilderOpticLateralOffsetInches(int pbuilder, double value);

  @JS('LobBuilderTwistInchesPerTurn')
  external int lobBuilderTwistInchesPerTurn(int pbuilder, double value);

  @JS('LobBuilderZeroAngleMOA')
  external int lobBuilderZeroAngleMoa(int pbuilder, double value);

  @JS('LobBuilderZeroAzimuthMOA')
  external int lobBuilderZeroAzimuthMoa(int pbuilder, double value);

  @JS('LobBuilderZeroDistanceYds')
  external int lobBuilderZeroDistanceYds(int pbuilder, double value);

  @JS('LobBuilderZeroImpactHeightInches')
  external int lobBuilderZeroImpactHeightInches(int pbuilder, double value);

  @JS('LobBuilderAltitudeOfFiringSiteFt')
  external int lobBuilderAltitudeOfFiringSiteFt(int pbuilder, double value);

  @JS('LobBuilderAirPressureInHg')
  external int lobBuilderAirPressureInHg(int pbuilder, double value);

  @JS('LobBuilderAltitudeOfBarometerFt')
  external int lobBuilderAltitudeOfBarometerFt(int pbuilder, double value);

  @JS('LobBuilderTemperatureDegF')
  external int lobBuilderTemperatureDegF(int pbuilder, double value);

  @JS('LobBuilderAltitudeOfThermometerFt')
  external int lobBuilderAltitudeOfThermometerFt(int pbuilder, double value);

  @JS('LobBuilderRelativeHumidityPercent')
  external int lobBuilderRelativeHumidityPercent(int pbuilder, double value);

  @JS('LobBuilderWindHeading')
  external int lobBuilderWindHeading(int pbuilder, int value);

  @JS('LobBuilderWindHeadingDeg')
  external int lobBuilderWindHeadingDeg(int pbuilder, double value);

  @JS('LobBuilderWindOrigin')
  external int lobBuilderWindOrigin(int pbuilder, int value);

  @JS('LobBuilderWindOriginDeg')
  external int lobBuilderWindOriginDeg(int pbuilder, double value);

  @JS('LobBuilderWindSpeedFps')
  external int lobBuilderWindSpeedFps(int pbuilder, double value);

  @JS('LobBuilderWindSpeedMph')
  external int lobBuilderWindSpeedMph(int pbuilder, double value);

  @JS('LobBuilderWindProfile')
  external int lobBuilderWindProfile(int pbuilder, int ppoints, int count);

  @JS('LobBuilderWindProfileHeading')
  external int lobBuilderWindProfileHeading(
    int pbuilder,
    int ppoints,
    int count,
  );

  @JS('LobBuilderWindShearExponent')
  external int lobBuilderWindShearExponent(int pbuilder, double value);

  @JS('LobBuilderAzimuthDeg')
  external int lobBuilderAzimuthDeg(int pbuilder, double value);

  @JS('LobBuilderLatitudeDeg')
  external int lobBuilderLatitudeDeg(int pbuilder, double value);

  @JS('LobBuilderRangeAngleDeg')
  external int lobBuilderRangeAngleDeg(int pbuilder, double value);

  @JS('LobBuilderMinimumSpeed')
  external int lobBuilderMinimumSpeed(int pbuilder, int value);

  @JS('LobBuilderMinimumEnergy')
  external int lobBuilderMinimumEnergy(int pbuilder, int value);

  @JS('LobBuilderMaximumTime')
  external int lobBuilderMaximumTime(int pbuilder, double value);

  @JS('LobBuilderStepSize')
  external int lobBuilderStepSize(int pbuilder, int value);

  // Build, context error inspection, and solvers
  @JS('LobBuilderBuild')
  external void lobBuilderBuild(int pbuilder, int presult);

  @JS('LobContextError')
  external int lobContextError(int pctx);

  @JS('LobContextSpeedOfSoundFps')
  external double lobContextSpeedOfSoundFps(int pctx);

  @JS('LobContextAirDensityLbsPerCuFt')
  external double lobContextAirDensityLbsPerCuFt(int pctx);

  @JS('LobContextGravityFpsSq')
  external double lobContextGravityFpsSq(int pctx);

  @JS('LobContextZeroAngleMoa')
  external double lobContextZeroAngleMoa(int pctx);

  @JS('LobContextZeroAzimuthMoa')
  external double lobContextZeroAzimuthMoa(int pctx);

  @JS('LobContextStabilityFactor')
  external double lobContextStabilityFactor(int pctx);

  @JS('LobContextAerodynamicJumpMoa')
  external double lobContextAerodynamicJumpMoa(int pctx);

  @JS('LobContextSplineCoefficients')
  external int lobContextSplineCoefficients(int pctx, int pcoefs, int count);

  @JS('LobSolve')
  external int lobSolve(int pctx, int pranges, int pouts, int size);

  @JS('LobSolveELR')
  external int lobSolveElr(int pctx, int pranges, int pouts, int size);

  @JS('LobSolveInverse')
  external int lobSolveInverse(int pctx, int pranges, int pouts, int size);

  @JS('LobSolveInverseELR')
  external int lobSolveInverseElr(int pctx, int pranges, int pouts, int size);

  // Unit conversions (43)
  @JS('LobMoaToMil')
  external double lobMoaToMil(double value);

  @JS('LobMoaToDeg')
  external double lobMoaToDeg(double value);

  @JS('LobMoaToIphy')
  external double lobMoaToIphy(double value);

  @JS('LobMoaToInch')
  external double lobMoaToInch(double value, double rangeFt);

  @JS('LobMilToMoa')
  external double lobMilToMoa(double value);

  @JS('LobMilToDeg')
  external double lobMilToDeg(double value);

  @JS('LobMilToIphy')
  external double lobMilToIphy(double value);

  @JS('LobMilToInch')
  external double lobMilToInch(double value, double rangeFt);

  @JS('LobDegToMoa')
  external double lobDegToMoa(double value);

  @JS('LobDegToMil')
  external double lobDegToMil(double value);

  @JS('LobInchToMoa')
  external double lobInchToMoa(double value, double rangeFt);

  @JS('LobInchToMil')
  external double lobInchToMil(double value, double rangeFt);

  @JS('LobInchToDeg')
  external double lobInchToDeg(double value, double rangeFt);

  @JS('LobJToFtLbs')
  external double lobJToFtLbs(double value);

  @JS('LobFtLbsToJ')
  external double lobFtLbsToJ(double value);

  @JS('LobMToYd')
  external double lobMToYd(double value);

  @JS('LobYdToFt')
  external double lobYdToFt(double value);

  @JS('LobMToFt')
  external double lobMToFt(double value);

  @JS('LobFtToIn')
  external double lobFtToIn(double value);

  @JS('LobMmToIn')
  external double lobMmToIn(double value);

  @JS('LobCmToIn')
  external double lobCmToIn(double value);

  @JS('LobYdToM')
  external double lobYdToM(double value);

  @JS('LobFtToM')
  external double lobFtToM(double value);

  @JS('LobFtToYd')
  external double lobFtToYd(double value);

  @JS('LobInToMm')
  external double lobInToMm(double value);

  @JS('LobInToCm')
  external double lobInToCm(double value);

  @JS('LobInToFt')
  external double lobInToFt(double value);

  @JS('LobPaToInHg')
  external double lobPaToInHg(double value);

  @JS('LobMbarToInHg')
  external double lobMbarToInHg(double value);

  @JS('LobPsiToInHg')
  external double lobPsiToInHg(double value);

  @JS('LobLbsToGrain')
  external double lobLbsToGrain(double value);

  @JS('LobGToGrain')
  external double lobGToGrain(double value);

  @JS('LobKgToGrain')
  external double lobKgToGrain(double value);

  @JS('LobKgSqMToPmsi')
  external double lobKgSqMToPmsi(double value);

  @JS('LobFpsToMps')
  external double lobFpsToMps(double value);

  @JS('LobMpsToFps')
  external double lobMpsToFps(double value);

  @JS('LobKphToMph')
  external double lobKphToMph(double value);

  @JS('LobKnToMph')
  external double lobKnToMph(double value);

  @JS('LobMsToS')
  external double lobMsToS(double value);

  @JS('LobUsToS')
  external double lobUsToS(double value);

  @JS('LobSToMs')
  external double lobSToMs(double value);

  @JS('LobSToUs')
  external double lobSToUs(double value);

  @JS('LobDegCToDegF')
  external double lobDegCToDegF(double value);
}

_WasmImportObject _createImports() {
  void onMemoryGrowth(int memoryIndex) {
    // Views are always re-acquired from exports.memory.buffer after allocations.
  }

  void unexpectedImport(String name) {
    throw StateError('lob: unexpected call to stubbed WASM import "$name"');
  }

  return _WasmImportObject(
    env: _WasmEnvImports(
      emscriptenNotifyMemoryGrowth: onMemoryGrowth.toJS,
      assertFail: (() => unexpectedImport('env:__assert_fail')).toJS,
      abort: (() => unexpectedImport('env:abort')).toJS,
    ),
    wasiSnapshotPreview1: _WasiImports(
      procExit: (() => unexpectedImport(
        'wasi_snapshot_preview1:proc_exit',
      )).toJS,
      fdClose: (() => unexpectedImport('wasi_snapshot_preview1:fd_close')).toJS,
      fdSeek: (() => unexpectedImport('wasi_snapshot_preview1:fd_seek')).toJS,
      fdWrite: (() => unexpectedImport('wasi_snapshot_preview1:fd_write')).toJS,
    ),
  );
}

String _readCStringFrom(_WasmExports exports, int ptr) {
  final bytes = exports.memory.buffer.toDart.asUint8List();
  var end = ptr;
  while (end < bytes.length && bytes[end] != 0) {
    end++;
  }
  return utf8.decode(Uint8List.sublistView(bytes, ptr, end));
}

// ---- Web backend implementation ----

final _WebLobBackend _backendInstance = _WebLobBackend();

/// Web `dart:js_interop` [LobBackend] singleton.
LobBackend get backend => _backendInstance;

final class _WebLobBackend implements LobBackend {
  bool _initialized = false;
  Future<void>? _initFuture;
  late _WasmExports _exports;
  late int _builderSize;
  late int _contextSize;
  late int _windPointSize;
  late int _outputSize;

  void _requireInitialized() {
    if (!_initialized) {
      throw StateError(
        'lob: call await initializeLob() before using lob on Web',
      );
    }
  }

  /// Always returns a fresh [ByteBuffer] view of WASM linear memory so memory
  /// growth (`WebAssembly.Memory.grow`) never leaves stale detached views.
  ByteBuffer _freshBuffer() => _exports.memory.buffer.toDart;

  Uint8List _uint8View(int offset, int length) =>
      _freshBuffer().asUint8List(offset, length);

  Uint32List _uint32View(int offset, int length) =>
      _freshBuffer().asUint32List(offset, length);

  Float32List _float32View(int offset, int length) =>
      _freshBuffer().asFloat32List(offset, length);

  Float64List _float64View(int offset, int length) =>
      _freshBuffer().asFloat64List(offset, length);

  int _malloc(int byteSize) {
    final ptr = _exports.malloc(byteSize).toUnsigned(32);
    if (ptr == 0) {
      throw StateError('lob: WebAssembly malloc($byteSize) failed');
    }
    return ptr;
  }

  int _callocBytes(int byteSize) {
    final ptr = _malloc(byteSize);
    _uint8View(ptr, byteSize).fillRange(0, byteSize, 0);
    return ptr;
  }

  @override
  Future<void> initialize() {
    if (_initialized) {
      return Future<void>.value();
    }
    final existing = _initFuture;
    if (existing != null) {
      return existing;
    }
    final future = _doInitialize();
    _initFuture = future;
    unawaited(
      future.then<void>(
        (_) {},
        onError: (Object _) {
          if (identical(_initFuture, future)) {
            _initFuture = null;
          }
        },
      ),
    );
    return future;
  }

  Future<void> _doInitialize() async {
    if (lobWasmBase64.isEmpty) {
      throw StateError(
        'lob: WebAssembly bytes are not staged; '
        'run cmake/stage-dart.cmake to build build/dart/',
      );
    }
    final wasmBytes = base64Decode(lobWasmBase64);
    final result = await _webAssembly
        .instantiate(wasmBytes.toJS, _createImports())
        .toDart;
    final exports = result.instance.exports;
    if (exports.initializeHook != null) {
      exports.callInitialize();
    }
    final ver = _readCStringFrom(exports, exports.lobVersion().toUnsigned(32));
    verifyAbiVersion(ver);

    final windPointSize = exports.lobWasmWindPointSize();
    if (windPointSize != _windPointByteSize) {
      throw StateError(
        'lob: unexpected LobWindPoint size $windPointSize '
        '(expected $_windPointByteSize)',
      );
    }

    _exports = exports;
    _builderSize = exports.lobBuilderSize();
    _contextSize = exports.lobContextSize();
    _windPointSize = windPointSize;
    _outputSize = exports.lobWasmOutputSize();
    _initialized = true;
  }

  @override
  String version() {
    _requireInitialized();
    return _readCStringFrom(_exports, _exports.lobVersion().toUnsigned(32));
  }

  @override
  BuilderHandle createBuilder() {
    _requireInitialized();
    final ptr = _callocBytes(_builderSize);
    try {
      _exports.lobBuilderInit(ptr);
      return _WebBuilderHandle(this, ptr);
    } catch (_) {
      _exports.free(ptr);
      rethrow;
    }
  }

  @override
  double moaToMil(double value) {
    _requireInitialized();
    return _exports.lobMoaToMil(value);
  }

  @override
  double moaToDeg(double value) {
    _requireInitialized();
    return _exports.lobMoaToDeg(value);
  }

  @override
  double moaToIphy(double value) {
    _requireInitialized();
    return _exports.lobMoaToIphy(value);
  }

  @override
  double moaToInch(double value, double rangeFt) {
    _requireInitialized();
    return _exports.lobMoaToInch(value, rangeFt);
  }

  @override
  double milToMoa(double value) {
    _requireInitialized();
    return _exports.lobMilToMoa(value);
  }

  @override
  double milToDeg(double value) {
    _requireInitialized();
    return _exports.lobMilToDeg(value);
  }

  @override
  double milToIphy(double value) {
    _requireInitialized();
    return _exports.lobMilToIphy(value);
  }

  @override
  double milToInch(double value, double rangeFt) {
    _requireInitialized();
    return _exports.lobMilToInch(value, rangeFt);
  }

  @override
  double degToMoa(double value) {
    _requireInitialized();
    return _exports.lobDegToMoa(value);
  }

  @override
  double degToMil(double value) {
    _requireInitialized();
    return _exports.lobDegToMil(value);
  }

  @override
  double inchToMoa(double value, double rangeFt) {
    _requireInitialized();
    return _exports.lobInchToMoa(value, rangeFt);
  }

  @override
  double inchToMil(double value, double rangeFt) {
    _requireInitialized();
    return _exports.lobInchToMil(value, rangeFt);
  }

  @override
  double inchToDeg(double value, double rangeFt) {
    _requireInitialized();
    return _exports.lobInchToDeg(value, rangeFt);
  }

  @override
  double jToFtLbs(double value) {
    _requireInitialized();
    return _exports.lobJToFtLbs(value);
  }

  @override
  double ftLbsToJ(double value) {
    _requireInitialized();
    return _exports.lobFtLbsToJ(value);
  }

  @override
  double mToYd(double value) {
    _requireInitialized();
    return _exports.lobMToYd(value);
  }

  @override
  double ydToFt(double value) {
    _requireInitialized();
    return _exports.lobYdToFt(value);
  }

  @override
  double mToFt(double value) {
    _requireInitialized();
    return _exports.lobMToFt(value);
  }

  @override
  double ftToIn(double value) {
    _requireInitialized();
    return _exports.lobFtToIn(value);
  }

  @override
  double mmToIn(double value) {
    _requireInitialized();
    return _exports.lobMmToIn(value);
  }

  @override
  double cmToIn(double value) {
    _requireInitialized();
    return _exports.lobCmToIn(value);
  }

  @override
  double ydToM(double value) {
    _requireInitialized();
    return _exports.lobYdToM(value);
  }

  @override
  double ftToM(double value) {
    _requireInitialized();
    return _exports.lobFtToM(value);
  }

  @override
  double ftToYd(double value) {
    _requireInitialized();
    return _exports.lobFtToYd(value);
  }

  @override
  double inToMm(double value) {
    _requireInitialized();
    return _exports.lobInToMm(value);
  }

  @override
  double inToCm(double value) {
    _requireInitialized();
    return _exports.lobInToCm(value);
  }

  @override
  double inToFt(double value) {
    _requireInitialized();
    return _exports.lobInToFt(value);
  }

  @override
  double paToInHg(double value) {
    _requireInitialized();
    return _exports.lobPaToInHg(value);
  }

  @override
  double mbarToInHg(double value) {
    _requireInitialized();
    return _exports.lobMbarToInHg(value);
  }

  @override
  double psiToInHg(double value) {
    _requireInitialized();
    return _exports.lobPsiToInHg(value);
  }

  @override
  double lbsToGrain(double value) {
    _requireInitialized();
    return _exports.lobLbsToGrain(value);
  }

  @override
  double gToGrain(double value) {
    _requireInitialized();
    return _exports.lobGToGrain(value);
  }

  @override
  double kgToGrain(double value) {
    _requireInitialized();
    return _exports.lobKgToGrain(value);
  }

  @override
  double kgSqMToPmsi(double value) {
    _requireInitialized();
    return _exports.lobKgSqMToPmsi(value);
  }

  @override
  double fpsToMps(double value) {
    _requireInitialized();
    return _exports.lobFpsToMps(value);
  }

  @override
  double mpsToFps(double value) {
    _requireInitialized();
    return _exports.lobMpsToFps(value);
  }

  @override
  double kphToMph(double value) {
    _requireInitialized();
    return _exports.lobKphToMph(value);
  }

  @override
  double knToMph(double value) {
    _requireInitialized();
    return _exports.lobKnToMph(value);
  }

  @override
  double msToS(double value) {
    _requireInitialized();
    return _exports.lobMsToS(value);
  }

  @override
  double usToS(double value) {
    _requireInitialized();
    return _exports.lobUsToS(value);
  }

  @override
  double sToMs(double value) {
    _requireInitialized();
    return _exports.lobSToMs(value);
  }

  @override
  double sToUs(double value) {
    _requireInitialized();
    return _exports.lobSToUs(value);
  }

  @override
  double degCToDegF(double value) {
    _requireInitialized();
    return _exports.lobDegCToDegF(value);
  }
}

/// Separate finalizer token holding WASM heap pointers owned by a builder.
///
/// Must NEVER reference [_WebBuilderHandle] so GC can collect the handle.
final class _WebBuilderState {
  _WebBuilderState(this._exports, this.builderPtr);

  final _WasmExports _exports;
  int builderPtr;
  int dragBuf1 = 0;
  int dragBuf2 = 0;
  int windBuf = 0;

  void releaseInputBuffers() {
    final d1 = dragBuf1;
    if (d1 != 0) {
      dragBuf1 = 0;
      _exports.free(d1);
    }
    final d2 = dragBuf2;
    if (d2 != 0) {
      dragBuf2 = 0;
      _exports.free(d2);
    }
    final w = windBuf;
    if (w != 0) {
      windBuf = 0;
      _exports.free(w);
    }
  }

  void releaseAll() {
    final ptr = builderPtr;
    if (ptr != 0) {
      builderPtr = 0;
      _exports.lobBuilderDestroy(ptr);
      _exports.free(ptr);
    }
    releaseInputBuffers();
  }
}

final class _WebBuilderHandle implements BuilderHandle {
  _WebBuilderHandle(this._backend, int builderPtr)
    : _state = _WebBuilderState(_backend._exports, builderPtr) {
    _finalizer.attach(this, _state, detach: _state);
  }

  static final Finalizer<_WebBuilderState> _finalizer = Finalizer(
    (state) => state.releaseAll(),
  );

  final _WebLobBackend _backend;
  final _WebBuilderState _state;
  bool _disposed = false;

  _WasmExports get _exports => _backend._exports;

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
    int Function(int, int, int, int) setter,
  ) {
    _ensureNotDisposed();
    requireEqualLength(xs, ys, xName, yName);
    final count = xs.length;
    final allocCount = count == 0 ? 1 : count;
    final byteSize = allocCount * Float32List.bytesPerElement;

    var newBuf1 = 0;
    var newBuf2 = 0;
    var committed = false;
    try {
      newBuf1 = _backend._malloc(byteSize);
      newBuf2 = _backend._malloc(byteSize);
      if (count > 0) {
        // Acquire fresh views AFTER both allocations complete.
        final view1 = _backend._float32View(newBuf1, count);
        final view2 = _backend._float32View(newBuf2, count);
        for (var i = 0; i < count; i++) {
          view1[i] = xs[i];
          view2[i] = ys[i];
        }
      }
      setter(_state.builderPtr, newBuf1, newBuf2, count);
      final old1 = _state.dragBuf1;
      final old2 = _state.dragBuf2;
      _state.dragBuf1 = newBuf1;
      _state.dragBuf2 = newBuf2;
      committed = true;
      if (old1 != 0) {
        _exports.free(old1);
      }
      if (old2 != 0) {
        _exports.free(old2);
      }
    } finally {
      if (!committed) {
        if (newBuf2 != 0) {
          _exports.free(newBuf2);
        }
        if (newBuf1 != 0) {
          _exports.free(newBuf1);
        }
      }
    }
  }

  @override
  void ballisticCoefficientPsi(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderBallisticCoefficientPsi(_state.builderPtr, value);
  }

  @override
  void bcAtmosphere(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderBcAtmosphere(_state.builderPtr, value);
  }

  @override
  void bcDragFunction(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderBcDragFunction(_state.builderPtr, value);
  }

  @override
  void diameterInch(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderDiameterInch(_state.builderPtr, value);
  }

  @override
  void meplatDiameterInch(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderMeplatDiameterInch(_state.builderPtr, value);
  }

  @override
  void baseDiameterInch(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderBaseDiameterInch(_state.builderPtr, value);
  }

  @override
  void lengthInch(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderLengthInch(_state.builderPtr, value);
  }

  @override
  void noseLengthInch(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderNoseLengthInch(_state.builderPtr, value);
  }

  @override
  void tailLengthInch(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderTailLengthInch(_state.builderPtr, value);
  }

  @override
  void ogiveRtR(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderOgiveRtR(_state.builderPtr, value);
  }

  @override
  void machVsDragTable(List<double> machs, List<double> drags) {
    _setFloatPairBuffers(
      machs,
      drags,
      'machs',
      'drags',
      (pbuilder, pmachs, pdrags, count) =>
          _exports.lobBuilderSplineFitTable(pbuilder, pmachs, pdrags, count),
    );
  }

  @override
  void bcVelocityBands(List<double> fps, List<double> bcs) {
    _setFloatPairBuffers(
      fps,
      bcs,
      'fps',
      'bcs',
      (pbuilder, pfps, pbcs, count) =>
          _exports.lobBuilderBcVelocityBands(pbuilder, pfps, pbcs, count),
    );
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
    var newBuf = 0;
    var committed = false;
    try {
      newBuf = _backend._malloc(splineCoefCount * Float32List.bytesPerElement);
      final view = _backend._float32View(newBuf, splineCoefCount);
      for (var i = 0; i < splineCoefCount; i++) {
        view[i] = coefs[i];
      }
      _exports.lobBuilderSplineCoefficients(_state.builderPtr, newBuf);
      final old1 = _state.dragBuf1;
      final old2 = _state.dragBuf2;
      _state.dragBuf1 = newBuf;
      _state.dragBuf2 = 0;
      committed = true;
      if (old1 != 0) {
        _exports.free(old1);
      }
      if (old2 != 0) {
        _exports.free(old2);
      }
    } finally {
      if (!committed && newBuf != 0) {
        _exports.free(newBuf);
      }
    }
  }

  @override
  void massGrains(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderMassGrains(_state.builderPtr, value);
  }

  @override
  void initialVelocityFps(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderInitialVelocityFps(_state.builderPtr, value);
  }

  @override
  void opticHeightInches(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderOpticHeightInches(_state.builderPtr, value);
  }

  @override
  void opticLateralOffsetInches(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderOpticLateralOffsetInches(_state.builderPtr, value);
  }

  @override
  void twistInchesPerTurn(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderTwistInchesPerTurn(_state.builderPtr, value);
  }

  @override
  void zeroAngleMoa(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderZeroAngleMoa(_state.builderPtr, value);
  }

  @override
  void zeroAzimuthMoa(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderZeroAzimuthMoa(_state.builderPtr, value);
  }

  @override
  void zeroDistanceYds(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderZeroDistanceYds(_state.builderPtr, value);
  }

  @override
  void zeroImpactHeightInches(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderZeroImpactHeightInches(_state.builderPtr, value);
  }

  @override
  void altitudeOfFiringSiteFt(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderAltitudeOfFiringSiteFt(_state.builderPtr, value);
  }

  @override
  void airPressureInHg(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderAirPressureInHg(_state.builderPtr, value);
  }

  @override
  void altitudeOfBarometerFt(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderAltitudeOfBarometerFt(_state.builderPtr, value);
  }

  @override
  void temperatureDegF(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderTemperatureDegF(_state.builderPtr, value);
  }

  @override
  void altitudeOfThermometerFt(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderAltitudeOfThermometerFt(_state.builderPtr, value);
  }

  @override
  void relativeHumidityPercent(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderRelativeHumidityPercent(_state.builderPtr, value);
  }

  @override
  void windHeadingClock(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderWindHeading(_state.builderPtr, value);
  }

  @override
  void windHeadingDeg(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderWindHeadingDeg(_state.builderPtr, value);
  }

  @override
  void windOriginClock(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderWindOrigin(_state.builderPtr, value);
  }

  @override
  void windOriginDeg(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderWindOriginDeg(_state.builderPtr, value);
  }

  @override
  void windSpeedFps(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderWindSpeedFps(_state.builderPtr, value);
  }

  @override
  void windSpeedMph(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderWindSpeedMph(_state.builderPtr, value);
  }

  void _windProfileImpl(List<WindPoint> points, {required bool origin}) {
    _ensureNotDisposed();
    void install(int ptr, int count) {
      if (origin) {
        _exports.lobBuilderWindProfileHeading(_state.builderPtr, ptr, count);
      } else {
        _exports.lobBuilderWindProfile(_state.builderPtr, ptr, count);
      }
    }

    if (points.isEmpty) {
      install(0, 0);
      final old = _state.windBuf;
      _state.windBuf = 0;
      if (old != 0) {
        _exports.free(old);
      }
      return;
    }
    final count = points.length;
    var newBuf = 0;
    var committed = false;
    try {
      newBuf = _backend._malloc(count * _backend._windPointSize);
      final view = _backend._float64View(newBuf, count * _windPointDoubleCount);
      for (var i = 0; i < count; i++) {
        final point = points[i];
        final base = i * _windPointDoubleCount;
        view[base] = point.rangeFt;
        view[base + 1] = point.originDeg;
        view[base + 2] = point.speedMph;
        view[base + 3] = point.heightFt ?? double.nan;
      }
      install(newBuf, count);
      final old = _state.windBuf;
      _state.windBuf = newBuf;
      committed = true;
      if (old != 0) {
        _exports.free(old);
      }
    } finally {
      if (!committed && newBuf != 0) {
        _exports.free(newBuf);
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
    _exports.lobBuilderWindShearExponent(_state.builderPtr, value);
  }

  @override
  void azimuthDeg(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderAzimuthDeg(_state.builderPtr, value);
  }

  @override
  void latitudeDeg(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderLatitudeDeg(_state.builderPtr, value);
  }

  @override
  void rangeAngleDeg(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderRangeAngleDeg(_state.builderPtr, value);
  }

  @override
  void minimumSpeed(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderMinimumSpeed(_state.builderPtr, value);
  }

  @override
  void minimumEnergy(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderMinimumEnergy(_state.builderPtr, value);
  }

  @override
  void maximumTime(double value) {
    _ensureNotDisposed();
    _exports.lobBuilderMaximumTime(_state.builderPtr, value);
  }

  @override
  void stepSize(int value) {
    _ensureNotDisposed();
    _exports.lobBuilderStepSize(_state.builderPtr, value);
  }

  @override
  void reset() {
    _ensureNotDisposed();
    _exports.lobBuilderReset(_state.builderPtr);
    _state.releaseInputBuffers();
  }

  @override
  ContextHandle build() {
    _ensureNotDisposed();
    final ctxPtr = _backend._callocBytes(_backend._contextSize);
    var transferred = false;
    try {
      _exports.lobBuilderBuild(_state.builderPtr, ctxPtr);
      final errorCode = _exports.lobContextError(ctxPtr);
      if (errorCode != 0) {
        throw LobError(errorCode);
      }
      final handle = _WebContextHandle(_backend, ctxPtr);
      transferred = true;
      return handle;
    } finally {
      if (!transferred) {
        _exports.free(ctxPtr);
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

/// Separate finalizer token holding the WASM heap pointer owned by a context.
///
/// Must NEVER reference [_WebContextHandle] so GC can collect the handle.
final class _WebContextState {
  _WebContextState(this._exports, this.ctxPtr);

  final _WasmExports _exports;
  int ctxPtr;
  int rangesPtr = 0;
  int outsPtr = 0;
  int flatPtr = 0;
  int scratchCapacity = 0;

  void releaseScratch() {
    if (flatPtr != 0) {
      _exports.free(flatPtr);
      flatPtr = 0;
    }
    if (outsPtr != 0) {
      _exports.free(outsPtr);
      outsPtr = 0;
    }
    if (rangesPtr != 0) {
      _exports.free(rangesPtr);
      rangesPtr = 0;
    }
    scratchCapacity = 0;
  }

  void release() {
    releaseScratch();
    final ptr = ctxPtr;
    if (ptr != 0) {
      ctxPtr = 0;
      _exports.free(ptr);
    }
  }
}

final class _WebContextHandle implements ContextHandle {
  _WebContextHandle(this._backend, int ctxPtr)
    : _state = _WebContextState(_backend._exports, ctxPtr) {
    _finalizer.attach(this, _state, detach: _state);
  }

  static final Finalizer<_WebContextState> _finalizer = Finalizer(
    (state) => state.release(),
  );

  final _WebLobBackend _backend;
  final _WebContextState _state;
  bool _disposed = false;

  _WasmExports get _exports => _backend._exports;

  void _ensureNotDisposed() {
    if (_disposed) {
      throw StateError('Context has been disposed');
    }
  }

  List<T> _solveImpl<T>(
    List<int> rangesFt,
    int Function(int pctx, int pranges, int pouts, int size) solver,
    T Function(
      int rangeFt,
      double rangeYds,
      double velocityFps,
      int energyFtLbs,
      double elevation,
      double deflection,
      double timeOfFlightSec,
      double mach,
    )
    rowBuilder,
  ) {
    _ensureNotDisposed();
    if (rangesFt.isEmpty) {
      return const [];
    }

    final count = rangesFt.length;
    if (count > _state.scratchCapacity) {
      var newRangesPtr = 0;
      var newOutsPtr = 0;
      var newFlatPtr = 0;
      try {
        newRangesPtr = _backend._malloc(count * Uint32List.bytesPerElement);
        newOutsPtr = _backend._malloc(count * _backend._outputSize);
        newFlatPtr = _backend._malloc(
          count * _outputDoubleCount * Float64List.bytesPerElement,
        );
      } catch (_) {
        if (newFlatPtr != 0) {
          _exports.free(newFlatPtr);
        }
        if (newOutsPtr != 0) {
          _exports.free(newOutsPtr);
        }
        if (newRangesPtr != 0) {
          _exports.free(newRangesPtr);
        }
        rethrow;
      }
      _state.releaseScratch();
      _state
        ..rangesPtr = newRangesPtr
        ..outsPtr = newOutsPtr
        ..flatPtr = newFlatPtr
        ..scratchCapacity = count;
    }

    final rangesPtr = _state.rangesPtr;
    final outsPtr = _state.outsPtr;
    final flatPtr = _state.flatPtr;

    // Acquire fresh view AFTER all allocations complete.
    final rangesView = _backend._uint32View(rangesPtr, count);
    for (var i = 0; i < count; i++) {
      rangesView[i] = rangesFt[i];
    }

    final solved = solver(_state.ctxPtr, rangesPtr, outsPtr, count);
    if (solved == 0) {
      return const [];
    }

    _exports.lobWasmOutputsToDoubles(outsPtr, solved, flatPtr);
    final sosFps = _exports.lobContextSpeedOfSoundFps(_state.ctxPtr);

    // Acquire fresh view AFTER WASM calls (in case linear memory grew).
    final flat = _backend._float64View(flatPtr, solved * _outputDoubleCount);
    return List<T>.generate(solved, (i) {
      final base = i * _outputDoubleCount;
      final rangeFt = flat[base].toInt();
      final velocityFps = flat[base + 1];
      final energyFtLbs = flat[base + 2].toInt();
      final elevation = flat[base + 3];
      final deflection = flat[base + 4];
      final timeOfFlightSec = flat[base + 5];
      final mach = velocityFps / sosFps;
      final rangeYds = _exports.lobFtToYd(rangeFt.toDouble());
      return rowBuilder(
        rangeFt,
        rangeYds,
        velocityFps,
        energyFtLbs,
        elevation,
        deflection,
        timeOfFlightSec,
        mach,
      );
    }, growable: false);
  }

  @override
  List<ForwardRow> solve(List<int> rangesFt, {required bool elr}) =>
      _solveImpl<ForwardRow>(
        rangesFt,
        (pctx, pranges, pouts, size) => elr
            ? _exports.lobSolveElr(pctx, pranges, pouts, size)
            : _exports.lobSolve(pctx, pranges, pouts, size),
        (
          rangeFt,
          rangeYds,
          velocityFps,
          energyFtLbs,
          elevation,
          deflection,
          timeOfFlightSec,
          mach,
        ) => ForwardRow(
          rangeFt: rangeFt,
          rangeYds: rangeYds,
          velocityFps: velocityFps,
          energyFtLbs: energyFtLbs,
          elevationInch: elevation,
          deflectionInch: deflection,
          timeOfFlightSec: timeOfFlightSec,
          mach: mach,
        ),
      );

  @override
  List<InverseRow> solveInverse(List<int> rangesFt, {required bool elr}) =>
      _solveImpl<InverseRow>(
        rangesFt,
        (pctx, pranges, pouts, size) => elr
            ? _exports.lobSolveInverseElr(pctx, pranges, pouts, size)
            : _exports.lobSolveInverse(pctx, pranges, pouts, size),
        (
          rangeFt,
          rangeYds,
          velocityFps,
          energyFtLbs,
          elevation,
          deflection,
          timeOfFlightSec,
          mach,
        ) => InverseRow(
          rangeFt: rangeFt,
          rangeYds: rangeYds,
          velocityFps: velocityFps,
          energyFtLbs: energyFtLbs,
          elevationMoa: elevation,
          deflectionMoa: deflection,
          timeOfFlightSec: timeOfFlightSec,
          mach: mach,
        ),
      );

  @override
  double get speedOfSoundFps {
    _ensureNotDisposed();
    return _exports.lobContextSpeedOfSoundFps(_state.ctxPtr);
  }

  @override
  double get airDensityLbsPerCuFt {
    _ensureNotDisposed();
    return _exports.lobContextAirDensityLbsPerCuFt(_state.ctxPtr);
  }

  @override
  double get gravityFpsSq {
    _ensureNotDisposed();
    return _exports.lobContextGravityFpsSq(_state.ctxPtr);
  }

  @override
  double get zeroAngleMoa {
    _ensureNotDisposed();
    return _exports.lobContextZeroAngleMoa(_state.ctxPtr);
  }

  @override
  double get zeroAzimuthMoa {
    _ensureNotDisposed();
    return _exports.lobContextZeroAzimuthMoa(_state.ctxPtr);
  }

  @override
  double get stabilityFactor {
    _ensureNotDisposed();
    return _exports.lobContextStabilityFactor(_state.ctxPtr);
  }

  @override
  double get aerodynamicJumpMoa {
    _ensureNotDisposed();
    return _exports.lobContextAerodynamicJumpMoa(_state.ctxPtr);
  }

  @override
  Float32List splineCoefficients() {
    _ensureNotDisposed();
    final ptr = _backend._malloc(splineCoefCount * Float32List.bytesPerElement);
    try {
      final copied = _exports.lobContextSplineCoefficients(
        _state.ctxPtr,
        ptr,
        splineCoefCount,
      );
      if (copied != splineCoefCount) {
        throw StateError('Failed to read spline coefficients from context');
      }
      return Float32List.fromList(_backend._float32View(ptr, splineCoefCount));
    } finally {
      _exports.free(ptr);
    }
  }

  @override
  void dispose() {
    if (_disposed) {
      return;
    }
    _disposed = true;
    _finalizer.detach(_state);
    _state.release();
  }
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
