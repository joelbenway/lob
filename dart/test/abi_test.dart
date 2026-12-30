// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

@TestOn('vm')
library;

import 'dart:io';
import 'dart:isolate';

import 'package:lob/src/abi_version.dart';
import 'package:lob/src/api.dart';
import 'package:lob/src/backend.dart';
import 'package:lob/src/backend_ffi.dart';
import 'package:test/test.dart';

String _readCmakeVersion() {
  final apiUri = Isolate.resolvePackageUriSync(
    Uri.parse('package:lob/src/api.dart'),
  );
  if (apiUri == null) {
    fail('Could not resolve package:lob/src/api.dart');
  }
  final packageRoot = apiUri.resolve('../../');
  final isStaged = Directory.fromUri(
    packageRoot.resolve('native/source'),
  ).existsSync();
  if (isStaged) {
    final pubspecFile = File.fromUri(packageRoot.resolve('pubspec.yaml'));
    if (!pubspecFile.existsSync()) {
      fail('Could not locate staged pubspec.yaml (${pubspecFile.path})');
    }
    final match = RegExp(
      r'^version:\s*(\d+\.\d+\.\d+)\s*$',
      multiLine: true,
    ).firstMatch(pubspecFile.readAsStringSync());
    if (match == null) {
      fail('Could not find version in ${pubspecFile.path}');
    }
    return match.group(1)!;
  }
  final cmakeFile = File.fromUri(packageRoot.resolve('../CMakeLists.txt'));
  if (!cmakeFile.existsSync()) {
    fail('Could not locate CMakeLists.txt (${cmakeFile.path})');
  }
  final match = RegExp(
    r'^\s*VERSION\s+(\d+\.\d+\.\d+)\s*$',
    multiLine: true,
  ).firstMatch(cmakeFile.readAsStringSync());
  if (match == null) {
    fail('Could not find PROJECT_VERSION in ${cmakeFile.path}');
  }
  return match.group(1)!;
}

void main() {
  group('ABI version compatibility', () {
    test('pre-1.0 requires exact major and minor match', () {
      expect(
        isCompatibleAbi((0, 16, 0), expectedMajor: 0, expectedMinor: 16),
        isTrue,
      );
      expect(
        isCompatibleAbi((0, 16, 5), expectedMajor: 0, expectedMinor: 16),
        isTrue,
      );
      expect(
        isCompatibleAbi((0, 15, 0), expectedMajor: 0, expectedMinor: 16),
        isFalse,
      );
      expect(
        isCompatibleAbi((0, 17, 0), expectedMajor: 0, expectedMinor: 16),
        isFalse,
      );
      expect(
        isCompatibleAbi((1, 0, 0), expectedMajor: 0, expectedMinor: 16),
        isFalse,
      );
    });

    test('post-1.0 allows minor forward compatibility within major', () {
      expect(
        isCompatibleAbi((1, 2, 0), expectedMajor: 1, expectedMinor: 0),
        isTrue,
      );
      expect(
        isCompatibleAbi((1, 0, 0), expectedMajor: 1, expectedMinor: 2),
        isFalse,
      );
      expect(
        isCompatibleAbi((2, 0, 0), expectedMajor: 1, expectedMinor: 0),
        isFalse,
      );
    });

    test('parseSemVer parses valid triples and rejects malformed strings', () {
      expect(parseSemVer('0.16.1'), equals((0, 16, 1)));
      expect(parseSemVer('1.2.3'), equals((1, 2, 3)));
      expect(() => parseSemVer('not-semver'), throwsStateError);
      expect(() => parseSemVer('0.16'), throwsStateError);
      expect(() => parseSemVer('0.016.1'), throwsStateError);
      expect(() => parseSemVer('01.16.1'), throwsStateError);
      expect(() => parseSemVer('0.16.01'), throwsStateError);
      expect(() => parseSemVer('0.16.1-rc1'), throwsStateError);
      expect(() => parseSemVer(''), throwsStateError);
    });

    test(
      'verifyAbiVersion accepts compatible and throws StateError otherwise',
      () {
        final (major, minor, _) = parseSemVer(_readCmakeVersion());
        expect(() => verifyAbiVersion('$major.$minor.0'), returnsNormally);
        expect(() => verifyAbiVersion('$major.$minor.1'), returnsNormally);
        expect(() => verifyAbiVersion('$major.$minor.99'), returnsNormally);
        expect(() => verifyAbiVersion('not-semver'), throwsStateError);
        if (minor > 0) {
          expect(
            () => verifyAbiVersion('$major.${minor - 1}.0'),
            throwsStateError,
          );
        }
        if (major == 0) {
          expect(
            () => verifyAbiVersion('$major.${minor + 1}.0'),
            throwsStateError,
          );
        }
        expect(() => verifyAbiVersion('${major + 1}.0.0'), throwsStateError);
      },
    );

    test('expectedAbi constants match CMakeLists.txt major.minor', () {
      final (major, minor, _) = parseSemVer(_readCmakeVersion());
      expect(expectedAbiMajor, equals(major));
      expect(expectedAbiMinor, equals(minor));
    });

    test('LobOutput FFI struct is packed to 40 bytes', () {
      expect(lobOutputStructSizeForTest, equals(40));
    });
  });

  group('Native FFI backend ABI and lifetime', () {
    test('version matches CMakeLists.txt and passes ABI epoch check', () async {
      await lobBackend.initialize();
      final version = lobBackend.version();
      expect(version, equals(_readCmakeVersion()));
      expect(() => verifyAbiVersion(version), returnsNormally);
    });

    test('FFI struct sizes and opaque buffer sizes match C ABI', () {
      expect(ffiLobWindPointSize, equals(32));
      expect(ffiLobOutputSize, equals(40));
      expect(ffiLobBuilderSize, greaterThanOrEqualTo(320));
      expect(ffiLobContextSize, greaterThan(0));
    });

    test(
      'BuilderHandle alignment, reset, repeated build, and dispose lifecycle',
      () {
        final builder = lobBackend.createBuilder();
        try {
          expect(ffiBuilderAddress(builder) % 8, equals(0));

          // Unconfigured builder fails with LobError and does not leak context.
          expect(builder.build, throwsA(isA<LobError>()));

          // Configure minimal valid rifle and build repeatedly.
          builder
            ..ballisticCoefficientPsi(0.243)
            ..bcDragFunction(DragFunction.g7.value)
            ..bcAtmosphere(Atmosphere.icao.value)
            ..massGrains(175.0)
            ..initialVelocityFps(2600)
            ..zeroDistanceYds(100.0);

          final ctx1 = builder.build();
          final ctx2 = builder.build();
          try {
            expect(ctx1.solve(const [], elr: false), isEmpty);
            expect(ctx1.solveInverse(const [], elr: false), isEmpty);

            final forward1 = ctx1.solve(const [0, 300, 900], elr: false);
            final forward2 = ctx2.solve(const [0, 300, 900], elr: false);
            expect(forward1, hasLength(3));
            expect(forward1, equals(forward2));
            expect(forward1[0].rangeFt, equals(0));
            expect(forward1[1].rangeFt, equals(300));
            expect(forward1[1].rangeYds, closeTo(100.0, 1e-9));
            expect(forward1[2].rangeFt, equals(900));
            expect(forward1[2].rangeYds, closeTo(300.0, 1e-9));

            final forwardElr = ctx1.solve(const [0, 300, 900], elr: true);
            expect(forwardElr, hasLength(3));

            final inv = ctx1.solveInverse(const [0, 300, 900], elr: false);
            final invElr = ctx1.solveInverse(const [0, 300, 900], elr: true);
            expect(inv, hasLength(3));
            expect(invElr, hasLength(3));
            expect(inv[0].elevationMoa, equals(0.0));
          } finally {
            ctx1.dispose();
            ctx1.dispose(); // idempotent
            ctx2.dispose();
          }

          // ContextHandle throws StateError after dispose.
          expect(() => ctx1.solve(const [300], elr: false), throwsStateError);
          expect(() => ctx1.solve(const [], elr: false), throwsStateError);
          expect(
            () => ctx1.solveInverse(const [300], elr: false),
            throwsStateError,
          );
          expect(
            () => ctx1.solveInverse(const [], elr: false),
            throwsStateError,
          );

          // Reset clears configuration; builder remains reusable.
          builder.reset();
          expect(builder.build, throwsA(isA<LobError>()));

          builder
            ..ballisticCoefficientPsi(0.5)
            ..initialVelocityFps(2800)
            ..zeroDistanceYds(100.0);
          final ctx3 = builder.build();
          expect(ctx3.solve(const [300], elr: false), hasLength(1));
          ctx3.dispose();
        } finally {
          builder.dispose();
          builder.dispose(); // idempotent
        }

        // BuilderHandle throws StateError after dispose.
        expect(builder.reset, throwsStateError);
        expect(builder.build, throwsStateError);
        expect(() => builder.ballisticCoefficientPsi(0.5), throwsStateError);
        expect(() => builder.initialVelocityFps(2600), throwsStateError);
        expect(
          () => builder.machVsDragTable(const [0.0, 5.0], const [0.1, 0.2]),
          throwsStateError,
        );
        expect(
          () => builder.windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
          ]),
          throwsStateError,
        );
      },
    );

    test(
      'retained drag/wind buffers clean up safely on replace, reset, and dispose',
      () {
        const machsA = [0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 5.0];
        const dragsA = [0.12, 0.12, 0.38, 0.34, 0.28, 0.23, 0.20];
        const machsB = [0.0, 0.6, 1.1, 1.6, 2.2, 3.5, 5.0];
        const dragsB = [0.13, 0.13, 0.39, 0.33, 0.27, 0.22, 0.19];

        final builder = lobBackend.createBuilder();
        try {
          builder
            ..diameterInch(0.308)
            ..massGrains(175.0)
            ..initialVelocityFps(2600)
            ..zeroDistanceYds(100.0);

          expect(ffiBuilderHasRetainedDragBuffers(builder), isFalse);
          expect(ffiBuilderHasRetainedWindBuffer(builder), isFalse);

          // Set custom Mach vs Drag table.
          builder.machVsDragTable(machsA, dragsA);
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);
          final ctxA = builder.build();
          expect(ctxA.solve(const [300, 900], elr: false), hasLength(2));
          ctxA.dispose();

          // Invalid replacement (mismatched lengths) throws without clobbering
          // the previously retained native buffers.
          expect(
            () => builder.machVsDragTable(const [0.0, 1.0], const [0.1]),
            throwsArgumentError,
          );
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);
          final ctxStillA = builder.build();
          expect(ctxStillA.solve(const [300], elr: false), hasLength(1));
          ctxStillA.dispose();

          // Replace Mach vs Drag table with new valid data.
          builder.machVsDragTable(machsB, dragsB);
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);
          final ctxB = builder.build();
          expect(ctxB.solve(const [300, 900], elr: false), hasLength(2));
          ctxB.dispose();

          // Replace drag slot with BC velocity bands.
          builder
            ..bcDragFunction(DragFunction.g7.value)
            ..bcVelocityBands(
              const [1800.0, 2400.0, 2800.0],
              const [0.235, 0.243, 0.248],
            );
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);
          final ctxBands = builder.build();
          expect(ctxBands.solve(const [300], elr: false), hasLength(1));
          ctxBands.dispose();

          // Invalid splineCoefficients length leaves previous buffers intact.
          expect(
            () => builder.splineCoefficients(const [1.0, 2.0]),
            throwsArgumentError,
          );
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);

          // Replace drag slot with 60 spline coefficients.
          builder.splineCoefficients(List<double>.filled(60, 0.0001));
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);
          final ctxSpline = builder.build();
          expect(ctxSpline.solve(const [300], elr: false), hasLength(1));
          ctxSpline.dispose();

          // Set and replace wind profile (including null heightFt -> NaN).
          builder.windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
            WindPoint(rangeFt: 600, originDeg: 270, speedMph: 5, heightFt: 10),
          ]);
          expect(ffiBuilderHasRetainedWindBuffer(builder), isTrue);
          final ctxWind1 = builder.build();
          expect(ctxWind1.solve(const [300, 900], elr: false), hasLength(2));
          ctxWind1.dispose();

          builder.windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 45, speedMph: 8, heightFt: 6),
          ]);
          expect(ffiBuilderHasRetainedWindBuffer(builder), isTrue);
          final ctxWind2 = builder.build();
          expect(ctxWind2.solve(const [300], elr: false), hasLength(1));
          ctxWind2.dispose();

          // Reset clears all retained native input buffers cleanly.
          builder.reset();
          expect(ffiBuilderHasRetainedDragBuffers(builder), isFalse);
          expect(ffiBuilderHasRetainedWindBuffer(builder), isFalse);

          // Re-populate and verify dispose cleans up retained buffers cleanly.
          builder
            ..machVsDragTable(machsA, dragsA)
            ..windProfile(const [
              WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
            ]);
          expect(ffiBuilderHasRetainedDragBuffers(builder), isTrue);
          expect(ffiBuilderHasRetainedWindBuffer(builder), isTrue);
        } finally {
          builder.dispose();
        }
        expect(ffiBuilderHasRetainedDragBuffers(builder), isFalse);
        expect(ffiBuilderHasRetainedWindBuffer(builder), isFalse);
      },
    );

    test('LobBuilderCopy copies builder state', () {
      final src = lobBackend.createBuilder();
      final dst = lobBackend.createBuilder();
      try {
        src
          ..ballisticCoefficientPsi(0.243)
          ..bcDragFunction(DragFunction.g7.value)
          ..massGrains(175.0)
          ..initialVelocityFps(2600)
          ..zeroDistanceYds(100.0);
        ffiCopyBuilderForTest(dst, src);
        final ctxSrc = src.build();
        final ctxDst = dst.build();
        try {
          expect(
            ctxDst.solve(const [300, 900], elr: false),
            equals(ctxSrc.solve(const [300, 900], elr: false)),
          );
        } finally {
          ctxSrc.dispose();
          ctxDst.dispose();
        }
        src.windProfile(const [
          WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
        ]);
        expect(() => ffiCopyBuilderForTest(dst, src), throwsStateError);
      } finally {
        src.dispose();
        dst.dispose();
      }
    });

    test('all 43 conversions and all 41 builder setters link and execute', () {
      // Exercise all 43 conversion functions so every @Native symbol resolves.
      expect(lobBackend.moaToMil(1.0), isA<double>());
      expect(lobBackend.moaToDeg(60.0), closeTo(1.0, 1e-9));
      expect(lobBackend.moaToIphy(1.0), closeTo(1.047, 1e-9));
      expect(lobBackend.moaToInch(1.0, 300.0), closeTo(1.047, 1e-9));
      expect(lobBackend.milToMoa(1.0), isA<double>());
      expect(lobBackend.milToDeg(1.0), isA<double>());
      expect(lobBackend.milToIphy(1.0), isA<double>());
      expect(lobBackend.milToInch(1.0, 300.0), isA<double>());
      expect(lobBackend.degToMoa(1.0), closeTo(60.0, 1e-9));
      expect(lobBackend.degToMil(1.0), isA<double>());
      expect(lobBackend.inchToMoa(1.047, 300.0), closeTo(1.0, 1e-9));
      expect(lobBackend.inchToMil(3.6, 300.0), isA<double>());
      expect(lobBackend.inchToDeg(1.0, 300.0), isA<double>());
      expect(lobBackend.jToFtLbs(1.0), isA<double>());
      expect(lobBackend.ftLbsToJ(1.0), isA<double>());
      expect(lobBackend.mToYd(1.0), isA<double>());
      expect(lobBackend.ydToFt(100.0), closeTo(300.0, 1e-12));
      expect(lobBackend.mToFt(1.0), isA<double>());
      expect(lobBackend.ftToIn(1.0), closeTo(12.0, 1e-12));
      expect(lobBackend.mmToIn(25.4), closeTo(1.0, 1e-6));
      expect(lobBackend.cmToIn(2.54), closeTo(1.0, 1e-6));
      expect(lobBackend.ydToM(1.0), isA<double>());
      expect(lobBackend.ftToM(1.0), isA<double>());
      expect(lobBackend.ftToYd(300.0), closeTo(100.0, 1e-12));
      expect(lobBackend.inToMm(1.0), closeTo(25.4, 1e-6));
      expect(lobBackend.inToCm(1.0), closeTo(2.54, 1e-6));
      expect(lobBackend.inToFt(12.0), closeTo(1.0, 1e-12));
      expect(lobBackend.paToInHg(101325.0), isA<double>());
      expect(lobBackend.mbarToInHg(1013.25), isA<double>());
      expect(lobBackend.psiToInHg(14.696), isA<double>());
      expect(lobBackend.lbsToGrain(1.0), closeTo(7000.0, 1e-6));
      expect(lobBackend.gToGrain(1.0), isA<double>());
      expect(lobBackend.kgToGrain(1.0), isA<double>());
      expect(lobBackend.kgSqMToPmsi(1.0), isA<double>());
      expect(lobBackend.fpsToMps(1.0), isA<double>());
      expect(lobBackend.mpsToFps(1.0), isA<double>());
      expect(lobBackend.kphToMph(1.0), isA<double>());
      expect(lobBackend.knToMph(1.0), isA<double>());
      expect(lobBackend.msToS(1000.0), closeTo(1.0, 1e-12));
      expect(lobBackend.usToS(1000000.0), closeTo(1.0, 1e-12));
      expect(lobBackend.sToMs(1.0), closeTo(1000.0, 1e-12));
      expect(lobBackend.sToUs(1.0), closeTo(1000000.0, 1e-12));
      expect(lobBackend.degCToDegF(0.0), closeTo(32.0, 1e-12));
      expect(lobBackend.degCToDegF(100.0), closeTo(212.0, 1e-12));

      // Exercise all 41 builder setters so every @Native symbol resolves.
      final builder = lobBackend.createBuilder();
      try {
        builder
          ..ballisticCoefficientPsi(0.243)
          ..bcAtmosphere(Atmosphere.icao.value)
          ..bcDragFunction(DragFunction.g7.value)
          ..diameterInch(0.308)
          ..meplatDiameterInch(0.07)
          ..baseDiameterInch(0.25)
          ..lengthInch(1.24)
          ..noseLengthInch(0.65)
          ..tailLengthInch(0.18)
          ..ogiveRtR(0.8)
          ..machVsDragTable(const [0.0, 1.0, 5.0], const [0.12, 0.38, 0.20])
          ..bcVelocityBands(const [1800.0, 2600.0], const [0.24, 0.245])
          ..splineCoefficients(List<double>.filled(60, 0.0001))
          ..massGrains(175.0)
          ..initialVelocityFps(2600)
          ..opticHeightInches(1.5)
          ..opticLateralOffsetInches(0.0)
          ..twistInchesPerTurn(10.0)
          ..zeroAngleMoa(4.0)
          ..zeroAzimuthMoa(0.0)
          ..zeroDistanceYds(100.0)
          ..zeroImpactHeightInches(0.0)
          ..altitudeOfFiringSiteFt(0.0)
          ..airPressureInHg(29.92)
          ..altitudeOfBarometerFt(0.0)
          ..temperatureDegF(59.0)
          ..altitudeOfThermometerFt(0.0)
          ..relativeHumidityPercent(50.0)
          ..windHeadingClock(ClockAngle.iii.value)
          ..windHeadingDeg(90.0)
          ..windOriginClock(ClockAngle.ix.value)
          ..windOriginDeg(270.0)
          ..windSpeedFps(14.67)
          ..windSpeedMph(10.0)
          ..windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
          ])
          ..windShearExponent(0.143)
          ..azimuthDeg(90.0)
          ..latitudeDeg(45.0)
          ..rangeAngleDeg(0.0)
          ..minimumSpeed(300)
          ..minimumEnergy(0)
          ..maximumTime(10.0)
          ..stepSize(36);
      } finally {
        builder.dispose();
      }
    });

    test(
      'backend_ffi.dart declares @Native bindings for all 97 lob.h symbols',
      () {
        final apiUri = Isolate.resolvePackageUriSync(
          Uri.parse('package:lob/src/api.dart'),
        )!;
        final packageRoot = apiUri.resolve('../../');
        final stagedHeader = File.fromUri(
          packageRoot.resolve('native/include/lob/lob.h'),
        );
        final headerFile = stagedHeader.existsSync()
            ? stagedHeader
            : File.fromUri(packageRoot.resolve('../include/lob/lob.h'));
        final ffiFile = File.fromUri(
          packageRoot.resolve('lib/src/backend_ffi.dart'),
        );
        final header = headerFile.readAsStringSync();
        final ffiSrc = ffiFile.readAsStringSync();

        final headerSymbols = RegExp(
          r'LOB_EXPORT\s+extern\s+[^;]+?\b(Lob[A-Za-z0-9]+)\s*\(',
        ).allMatches(header).map((m) => m.group(1)!).toSet();
        final boundSymbols = RegExp(
          r"symbol:\s*'(Lob[A-Za-z0-9]+)'",
        ).allMatches(ffiSrc).map((m) => m.group(1)!).toSet();

        expect(headerSymbols, hasLength(107));
        expect(boundSymbols, equals(headerSymbols));
      },
    );
  });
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
